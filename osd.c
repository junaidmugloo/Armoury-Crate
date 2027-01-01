// ASUS firmware notifications. No keyboard hook or input injection.
#include <wbemidl.h>
#include <oleauto.h>
#define FN_NOTICE (WM_APP+71)
#define FN_STATUS (WM_APP+72)
#define FN_CHECK_LIGHT 1000
#define FN_TEST 1001
#define FN_PANEL 1002
#define FN_DELAY 7
#define FN_LEFT 178
#define FN_RIGHT 179
static HWND toast;
static HANDLE stopped,watch_thread;
static HPOWERNOTIFY panel_notify;
static const GUID brightness_setting={0x8ffee2c6,0x2d01,0x46be,{0xad,0xb9,0x39,0x8a,0xdd,0xc5,0xb4,0xff}};
static volatile LONG fn_enabled=1;
static int fn_status,fn_last,delayed_key,fn_level=-1,panel_level=-1;
static const WCHAR *caption,*shortcut;
static WCHAR value_text[32];
static int bar,bar_max;

static IEnumWbemClassObject *subscribe_keys(IWbemServices *svc) {
    BSTR lang=SysAllocString(L"WQL"), q=SysAllocString(L"SELECT * FROM AsusAtkWmiEvent");
    IEnumWbemClassObject *events=NULL;
    HRESULT hr=IWbemServices_ExecNotificationQuery(svc,lang,q,
        WBEM_FLAG_FORWARD_ONLY|WBEM_FLAG_RETURN_IMMEDIATELY,NULL,&events);
    SysFreeString(q); SysFreeString(lang);
    return SUCCEEDED(hr) ? events : NULL;
}
static DWORD WINAPI watch_asus(LPVOID target) {
    HWND dest=(HWND)target;
    HRESULT com=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    IWbemLocator *loc=NULL;
    IWbemServices *svc=NULL;
    IEnumWbemClassObject *events=NULL;
    ULONGLONG retry=0,sample=0;
    int previous=-1,reported=0;
    while(WaitForSingleObject(stopped,0)==WAIT_TIMEOUT) {
        // Effect shortcuts use WMI even when the user hides popup feedback.
        int feedback=InterlockedCompareExchange(&fn_enabled,0,0);
        if(!feedback) previous=-1;
        if(!events && GetTickCount64()>=retry) {
            if(svc) { IWbemServices_Release(svc);svc=NULL; }
            if(SUCCEEDED(com) && !loc) CoCreateInstance(&CLSID_WbemLocator,NULL,
                    CLSCTX_INPROC_SERVER,&IID_IWbemLocator,(void**)&loc);
            if(loc) {
                BSTR ns=SysAllocString(L"ROOT\\WMI");
                HRESULT hr=IWbemLocator_ConnectServer(loc,ns,NULL,NULL,NULL,WBEM_FLAG_CONNECT_USE_MAX_WAIT,
                                                     NULL,NULL,&svc);
                SysFreeString(ns);
                if(SUCCEEDED(hr) && SUCCEEDED(CoSetProxyBlanket((IUnknown*)svc,RPC_C_AUTHN_WINNT,
                    RPC_C_AUTHZ_NONE,NULL,RPC_C_AUTHN_LEVEL_CALL,RPC_C_IMP_LEVEL_IMPERSONATE,NULL,EOAC_NONE)))
                    events=subscribe_keys(svc);
            }
            retry=GetTickCount64()+15000;
        }
        int status=events ? 1 : 2;
        if(reported!=status) { PostMessageW(dest,FN_STATUS,status,0);reported=status; }
        if(feedback && GetTickCount64()>=sample) {
            int level=state_of(BACKLIGHT);
            if(level>=0) {
                level &= 3;
                if(previous>=0 && previous!=level) PostMessageW(dest,FN_NOTICE,FN_CHECK_LIGHT,level);
                previous=level;
            }
            sample=GetTickCount64()+700;
        }
        if(!events) { WaitForSingleObject(stopped,350);continue; }
        IWbemClassObject *item=NULL;
        ULONG n=0;
        HRESULT hr=IEnumWbemClassObject_Next(events,350,1,&item,&n);
        if(n && item) {
            VARIANT v;
            VariantInit(&v);
            if(SUCCEEDED(IWbemClassObject_Get(item,L"EventID",0,&v,NULL,NULL)) &&
               (V_VT(&v)==VT_I4 || V_VT(&v)==VT_UI4) && V_UI4(&v)<256)
                PostMessageW(dest,FN_NOTICE,V_UI4(&v),0);
            VariantClear(&v);
            IWbemClassObject_Release(item);
        }
        if(FAILED(hr) || hr==WBEM_S_FALSE) {
            IEnumWbemClassObject_Release(events);events=NULL;retry=GetTickCount64()+2000;
        }
    }
    if(events) IEnumWbemClassObject_Release(events);
    if(svc) IWbemServices_Release(svc);
    if(loc) IWbemLocator_Release(loc);
    if(SUCCEEDED(com)) CoUninitialize();
    return 0;
}

static void osd_text(HDC dc,int x,int y,int size,COLORREF color,const WCHAR *s,UINT align) {
    HFONT f=CreateFontW(-size,0,0,0,600,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI Semibold");
    HGDIOBJ old=SelectObject(dc,f);
    SetTextColor(dc,color);SetTextAlign(dc,align|TA_TOP);
    TextOutW(dc,x,y,s,lstrlenW(s));
    SelectObject(dc,old);DeleteObject(f);
}
static void osd_rect(HDC dc,int x,int y,int width,int height,int color) {
    RECT r={x,y,x+width,y+height};
    SetDCBrushColor(dc,rgb(color));FillRect(dc,&r,GetStockObject(DC_BRUSH));
}
static LRESULT CALLBACK toast_proc(HWND win,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_NCHITTEST:return HTTRANSPARENT;
    case WM_ERASEBKGND:return 1;
    case WM_TIMER:
        KillTimer(win,1);ShowWindow(win,SW_HIDE);return 0;
    case WM_PAINT:{
        PAINTSTRUCT paint;
        HDC dc=BeginPaint(win,&paint);
        RECT r;GetClientRect(win,&r);
        SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,348,84,NULL);
        SetViewportExtEx(dc,r.right,r.bottom,NULL); SetBkMode(dc,TRANSPARENT);
        osd_rect(dc,0,0,348,84,palette[UI_CARD]);
        osd_rect(dc,0,0,4,84,palette[UI_ACCENT]);
        if(caption && shortcut) {
            osd_text(dc,20,12,13,rgb(palette[UI_HIGHLIGHT]),shortcut,TA_LEFT);
            osd_text(dc,20,32,19,rgb(palette[UI_INK]),caption,TA_LEFT);
            osd_text(dc,327,33,17,rgb(palette[UI_MUTED]),value_text,TA_RIGHT);
            if(bar_max>0) {
                osd_rect(dc,20,65,307,4,palette[UI_EDGE]);
                if(bar>0) osd_rect(dc,20,65,307*bar/bar_max,4,palette[UI_ACCENT]);
            }
        }
        EndPaint(win,&paint);return 0;
    }}
    return DefWindowProcW(win,msg,wp,lp);
}
static int toast_info(int code,int level) {
    const WCHAR *key=NULL,*title=NULL,*value=L"";
    int maximum=0;
    switch(code) {
    case FN_TEST:key=L"ARMORY LITE";title=L"Fn popups are on";value=L"Test";break;
    case 196:case 197:case 199:case FN_CHECK_LIGHT:
        key=code==196?L"Fn + Up":code==197?L"Fn + Down":L"ARMORY LITE";
        title=L"Keyboard brightness";
        if(level>=0 && level<=3) {maximum=3;value=(const WCHAR*[]){L"Off",L"Low",L"Mid",L"High"}[level];}
        break;
    case FN_LEFT:case FN_RIGHT:
        key=code==FN_LEFT?L"Fn + Left":L"Fn + Right";
        title=L"Keyboard lighting";
        value=level>=0 && level<5 ?
            (const WCHAR*[]){L"Static",L"Breathing",L"Color cycle",L"Strobe",L"Equalizer"}[level] : L"Failed";
        break;
    case 174:case 153:key=L"Fn + F5";title=L"Fan mode shortcut";break;
    case 124:key=L"Fn + F4";title=L"Microphone toggle";break;
    case 107:key=L"Fn + F10";title=L"Touchpad toggle";break;
    case 79:key=L"Fn + Windows";title=L"Windows key lock";break;
    case 136:key=L"Fn + F12";title=L"Airplane mode shortcut";break;
    case 51:case 53:key=L"Fn + F6";title=L"Display toggle";break;
    case 16:case 32:case FN_PANEL:
        key=code==16?L"Fn + F7":code==32?L"Fn + F8":L"ARMORY LITE";
        title=L"Display brightness";
        if(level>=0 && level<=100) maximum=100;
        break;
    case 56:key=L"ASUS";title=L"Armoury Crate shortcut";break;
    default:return 0;
    }
    caption=title;shortcut=key;bar=level;bar_max=maximum;
    if(maximum==100) swprintf(value_text,32,L"%d%%",level);
    else lstrcpynW(value_text,value,32);
    return 1;
}
static void show_toast(int code,int level) {
    if(!toast || !fn_enabled || !toast_info(code,level)) return;
    if(code!=FN_TEST) fn_last=code;
    RECT work;SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    int dpi=GetDpiForSystem(),tw=MulDiv(348,dpi,96),th=MulDiv(84,dpi,96);
    SetWindowPos(toast,HWND_TOPMOST,(work.left+work.right-tw)/2,work.top+MulDiv(32,dpi,96),
        tw,th,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    InvalidateRect(toast,NULL,FALSE);UpdateWindow(toast);SetTimer(toast,1,1800,NULL);
}
static void fn_event(int code,int level) {
    // Dispatch to Blood so shortcuts, profiles and the Lighting page share state.
    if(code==FN_LEFT || code==FN_RIGHT) {
        pending=code;
        return;
    }
    if(!fn_enabled) return;
    if(code==196 || code==197 || code==199) {
        delayed_key=code;SetTimer(window,FN_DELAY,120,NULL);return;
    }
    if(code==FN_CHECK_LIGHT) {
        if(fn_level==level) return;
        fn_level=level;
    }
    if(code==16 || code==32) level=panel_level;
    show_toast(code,level);
}
void pc_effect_feedback(int code,int effect) {
    if(check_only || (code!=FN_LEFT && code!=FN_RIGHT)) return;
    fn_last=code;
    show_toast(code,effect);
}
static void start_osd(HINSTANCE app) {
    load_theme();
    WNDCLASSW cls={.lpfnWndProc=toast_proc,.hInstance=app,.lpszClassName=L"ArmoryLiteFnPopup"};
    if(!RegisterClassW(&cls)) return;
    toast=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_TRANSPARENT|WS_EX_LAYERED,
        cls.lpszClassName,L"Armory Lite Fn",WS_POPUP,0,0,0,0,NULL,NULL,app,NULL);
    if(!toast) return;
    SetLayeredWindowAttributes(toast,0,249,LWA_ALPHA);
    int rounded=2; DwmSetWindowAttribute(toast,33,&rounded,sizeof rounded);
    fn_enabled=recall(L"FnPopups",1)!=0;
    fn_level=pc_capability(1);
    panel_notify=RegisterPowerSettingNotification(window,&brightness_setting,DEVICE_NOTIFY_WINDOW_HANDLE);
    stopped=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(stopped && tuf_model()) watch_thread=CreateThread(NULL,0,watch_asus,window,0,NULL);
}
static void stop_osd(void) {
    if(panel_notify) UnregisterPowerSettingNotification(panel_notify);
    if(stopped) {
        SetEvent(stopped);
        if(!watch_thread || WaitForSingleObject(watch_thread,800)==WAIT_OBJECT_0) CloseHandle(stopped);
        if(watch_thread) CloseHandle(watch_thread);
    }
    if(toast) DestroyWindow(toast);
}
int pc_osd(int action) {
    if(check_only) return action==5 ? 1 : 0;
    if(action==0 || action==1) {
        InterlockedExchange(&fn_enabled,action);
        remember(L"FnPopups",action);
        if(!action) ShowWindow(toast,SW_HIDE);
        else show_toast(FN_TEST,0);
    } else if(action==2) show_toast(FN_TEST,0);
    else if(action==3) return !toast || !watch_thread ? -1 : fn_status;
    else if(action==4) return fn_last;
    return fn_enabled;
}
