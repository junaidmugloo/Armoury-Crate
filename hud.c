// Non-activating, click-through overlay. Count foreground DirectX present
// calls in memory when Windows permits a real-time ETW session.
#include <evntrace.h>
#include <evntcons.h>
#define HUD_TIMER 11
#define HUD_FPS (WM_APP+76)
static const GUID dxgi_provider={0xca11c036,0x0102,0x4a2d,{0xa6,0xad,0xf0,0x3c,0xfe,0xd5,0xd3,0xc9}};
static const GUID d3d_provider={0x783aca0a,0x790e,0x4d7f,{0x84,0x51,0xaa,0x85,0x05,0x11,0xc6,0xb9}};
static struct {
    HWND win;
    int stats[5];
    ULONGLONG last;
    uint64_t cpu_total,cpu_idle;
    TRACEHANDLE session,reader;
    HANDLE thread;
    ULONG trace_error;
    HANDLE helper;
    int helper_ready;
    volatile LONG target,frames;
    struct {EVENT_TRACE_PROPERTIES info;WCHAR name[80];} props;
} hud;

static void WINAPI frame_event(PEVENT_RECORD e) {
    if(e->EventHeader.ProcessId!=(DWORD)InterlockedCompareExchange(&hud.target,0,0)) return;
    int id=e->EventHeader.EventDescriptor.Id;
    if(id==42 && IsEqualGUID(&e->EventHeader.ProviderId,&dxgi_provider)) {
        DWORD flags=0;
        if(e->UserDataLength>=12) memcpy(&flags,(BYTE*)e->UserData+8,4);
        if(flags&1) return; // DXGI_PRESENT_TEST does not submit a frame
    } else if(id!=1 || !IsEqualGUID(&e->EventHeader.ProviderId,&d3d_provider)) return;
    InterlockedIncrement(&hud.frames);
}
static DWORD WINAPI frame_reader(LPVOID unused) {
    TRACEHANDLE reader=hud.reader;
    return ProcessTrace(&reader,1,NULL,NULL);
}
static void stop_frames(void) {
    if(hud.session) ControlTraceW(hud.session,NULL,&hud.props.info,EVENT_TRACE_CONTROL_STOP);
    if(hud.reader && hud.reader!=INVALID_PROCESSTRACE_HANDLE) CloseTrace(hud.reader);
    if(hud.thread) {WaitForSingleObject(hud.thread,INFINITE); CloseHandle(hud.thread);}
    hud.thread=NULL;hud.session=hud.reader=0;
    InterlockedExchange(&hud.target,0);InterlockedExchange(&hud.frames,0);
}
static void start_frames(void) {
    WCHAR name[80];
    swprintf(name,80,L"ArmoryLite-Frames-%lu",GetCurrentProcessId());
    ZeroMemory(&hud.props,sizeof(hud.props));
    EVENT_TRACE_PROPERTIES *p=&hud.props.info;
    p->Wnode.BufferSize=sizeof(hud.props);
    p->Wnode.Flags=WNODE_FLAG_TRACED_GUID;
    p->Wnode.ClientContext=1;
    p->BufferSize=16;p->MinimumBuffers=4;p->MaximumBuffers=16;
    p->FlushTimer=1;p->LogFileMode=EVENT_TRACE_REAL_TIME_MODE|EVENT_TRACE_NO_PER_PROCESSOR_BUFFERING;
    p->LoggerNameOffset=sizeof(*p);
    TRACEHANDLE session=0;
    hud.trace_error=StartTraceW(&session,name,p);
    if(hud.trace_error!=ERROR_SUCCESS) return;
    hud.session=session;
    ULONG a=EnableTraceEx2(session,&dxgi_provider,EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                           TRACE_LEVEL_INFORMATION,2,0,0,NULL);
    ULONG b=EnableTraceEx2(session,&d3d_provider,EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                           TRACE_LEVEL_INFORMATION,2,0,0,NULL);
    if(a && b) {stop_frames();return;}
    EVENT_TRACE_LOGFILEW log={0};
    log.LoggerName=name;
    log.ProcessTraceMode=PROCESS_TRACE_MODE_REAL_TIME|PROCESS_TRACE_MODE_EVENT_RECORD;
    log.EventRecordCallback=frame_event;
    hud.reader=OpenTraceW(&log);
    if(hud.reader==INVALID_PROCESSTRACE_HANDLE ||
       !(hud.thread=CreateThread(NULL,0,frame_reader,NULL,0,NULL))) stop_frames();
}
// Optional one-session counter. Only this isolated process requests Windows
// tracing rights, never the dashboard, game launcher or hardware controls.
static int fps_helper(void) {
    HWND target=FindWindowW(L"ArmoryLiteStats",L"Armory Lite Stats");
    DWORD owner=0;
    if(!target || !GetWindowThreadProcessId(target,&owner)) return 0;
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,owner);
    if(!process) return 0;
    WCHAR path[MAX_PATH],exe[MAX_PATH];
    DWORD length=MAX_PATH;
    if(!QueryFullProcessImageNameW(process,0,path,&length) ||
       !GetModuleFileNameW(NULL,exe,MAX_PATH) || _wcsicmp(path,exe)) {
        CloseHandle(process);return 0;
    }
    start_frames();
    ULONGLONG last=GetTickCount64();
    while(hud.thread && WaitForSingleObject(hud.thread,0)==WAIT_TIMEOUT) {
        DWORD current=0,pid=0;
        if(!GetWindowThreadProcessId(target,&current) || current!=owner) break;
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        if(pid==owner) pid=0;
        DWORD old=(DWORD)InterlockedExchange(&hud.target,pid);
        LONG total=InterlockedExchange(&hud.frames,0);
        ULONGLONG now=GetTickCount64(),dt=now-last;
        int fps=old==pid && pid && total>0 && dt?(int)((1000ULL*total+dt/2)/dt):-1;
        if(!PostMessageW(target,HUD_FPS,GetCurrentProcessId(),fps)) break;
        last=now;
        if(WaitForSingleObject(process,1000)!=WAIT_TIMEOUT) break;
    }
    stop_frames();CloseHandle(process);
    return 0;
}
static int request_fps(void) {
    if(check_only || !hud.win || hud.thread || hud.helper || hud.trace_error!=ERROR_ACCESS_DENIED) return 0;
    WCHAR exe[MAX_PATH];
    DWORD len=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!len || len>=MAX_PATH) return 0;
    SHELLEXECUTEINFOW run={.cbSize=sizeof(run),.fMask=SEE_MASK_NOCLOSEPROCESS,
        .hwnd=window,.lpVerb=L"runas",.lpFile=exe,.lpParameters=L"--fps",.nShow=SW_HIDE};
    if(!ShellExecuteExW(&run)) return 0;
    hud.helper=run.hProcess;
    return hud.helper!=NULL;
}
static LRESULT CALLBACK hud_proc(HWND win,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==HUD_FPS) {
        if(hud.helper && wp==GetProcessId(hud.helper) && lp>=-1 && lp<100000) {
            hud.helper_ready=1;
            hud.stats[4]=(int)lp;
            InvalidateRect(win,NULL,FALSE);
        }
        return 0;
    }
    if(msg==WM_NCHITTEST) return HTTRANSPARENT;
    if(msg==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if(msg!=WM_PAINT) return DefWindowProcW(win,msg,wp,lp);
    PAINTSTRUCT paint;
    HDC dc=BeginPaint(win,&paint);
    RECT r;GetClientRect(win,&r);
    SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,368,57,NULL);
    SetViewportExtEx(dc,r.right,r.bottom,NULL);SetBkMode(dc,TRANSPARENT);
    osd_rect(dc,0,0,368,57,palette[UI_CARD]);
    osd_rect(dc,0,0,3,57,palette[UI_ACCENT]);
    const WCHAR *labels[]={L"CPU",L"GPU",L"RAM",L"GPU TEMP",L"FPS"};
    for(int i=0;i<5;i++) {
        WCHAR value[28]=L"\x2014";
        if(hud.stats[i]>=0) swprintf(value,28,L"%d%ls",hud.stats[i],i<3?L"%":i==3?L"\x00b0""C":L"");
        int x=38+i*72;
        osd_text(dc,x,7,11,rgb(palette[UI_MUTED]),labels[i],TA_CENTER);
        osd_text(dc,x,23,18,rgb(palette[i==4?UI_HIGHLIGHT:UI_INK]),value,TA_CENTER);
    }
    EndPaint(win,&paint);
    return 0;
}
static void hud_tick(void) {
    if(!hud.win || check_only) return;
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    if(pid==GetCurrentProcessId()) pid=0;
    DWORD old=(DWORD)InterlockedExchange(&hud.target,(LONG)pid);
    LONG count_frames=InterlockedExchange(&hud.frames,0);
    ULONGLONG now=GetTickCount64(),dt=now-hud.last;
    if(hud.helper && WaitForSingleObject(hud.helper,0)!=WAIT_TIMEOUT) {
        CloseHandle(hud.helper);hud.helper=NULL;hud.helper_ready=0;
    }
    if(!hud.helper_ready) hud.stats[4]=pid && pid==old && count_frames>0 && dt ?
        (int)((1000ULL*count_frames+dt/2)/dt):-1;
    hud.last=now;
    hud.stats[0]=cpu_sample(&hud.cpu_total,&hud.cpu_idle);
    hud.stats[1]=pc_read(9);hud.stats[2]=pc_read(1);hud.stats[3]=pc_read(10);
    InvalidateRect(hud.win,NULL,FALSE);
}
static void hud_stop(void) {
    if(!hud.win) return;
    KillTimer(window,HUD_TIMER);
    stop_frames();
    DestroyWindow(hud.win);hud.win=NULL;release_gpu();
    if(hud.helper) {CloseHandle(hud.helper);hud.helper=NULL;}
    hud.helper_ready=0;
    hud.cpu_total=hud.cpu_idle=0;
}
static int hud_start(void) {
    if(check_only || !window) return 0;
    HINSTANCE app=GetModuleHandleW(NULL);
    WNDCLASSW cls={.lpfnWndProc=hud_proc,.hInstance=app,.lpszClassName=L"ArmoryLiteStats"};
    if(!RegisterClassW(&cls) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return 0;
    int dpi=GetDpiForSystem();
    hud.win=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_TRANSPARENT|WS_EX_LAYERED,
        cls.lpszClassName,L"Armory Lite Stats",WS_POPUP,14,14,MulDiv(368,dpi,96),MulDiv(57,dpi,96),
        NULL,NULL,app,NULL);
    if(!hud.win) return 0;
    SetLayeredWindowAttributes(hud.win,0,235,LWA_ALPHA);
    int rounded=2;DwmSetWindowAttribute(hud.win,33,&rounded,sizeof rounded);
    if(!SetTimer(window,HUD_TIMER,1000,NULL)) {hud_stop();return 0;}
    start_frames();hud_tick();
    ShowWindow(hud.win,SW_SHOWNOACTIVATE);
    return 1;
}
