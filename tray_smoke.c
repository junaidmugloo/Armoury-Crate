// Run on an interactive Windows desktop. Creates a separate temporary tray icon.
// No Blood event consumer is attached, so synthetic Fn messages never write to hardware.
#include "native.c"
#define CHECK(expr) do { if(!(expr)) { fprintf(stderr,"Failed at line %d: %s\n",__LINE__,#expr); result=1; goto done; } } while(0)
static void pump_for(DWORD ms) {
    ULONGLONG until=GetTickCount64()+ms;
    do {
        MSG msg;
        while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)) DispatchMessageW(&msg);
        Sleep(10);
    } while(GetTickCount64()<until);
}
int main(void) {
    int result=0;
    HINSTANCE inst=GetModuleHandleW(NULL);
    WNDCLASSW cls={.lpfnWndProc=proc,.hInstance=inst,.lpszClassName=L"ArmoryLiteTrayCheck"};
    if(!RegisterClassW(&cls)) return 2;
    w=W;h=H;
    window=CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,L"Armory Lite tray check",
        WS_POPUP,0,0,1,1,NULL,NULL,inst,NULL);
    if(!window) return 3;
    CHECK(create_canvas());
    start_osd(inst);
    displayed=1;
    ShowWindow(window,SW_SHOWNOACTIVATE);
    SetTimer(window,1,1000,NULL);
    for(int i=0;i<60 && !fn_status;i++) pump_for(100);
    CHECK(fn_status==1);
    for(int i=0;i<4;i++) {
        pending=0;
        if(i%2) pending=4; // the dashboard X button
        else SendMessageW(window,WM_CLOSE,0,0);
        CHECK(pending==4 && pc_event()==4);
        CHECK(pc_background() && !IsWindowVisible(window) && !canvas && !bits && !device);
        CHECK(!KillTimer(window,1));
        pump_for(150);
        SendMessageW(window,WM_DISPLAYCHANGE,0,0);
        SendMessageW(window,WM_TIMER,1,0);
        CHECK(!pending && fn_status==1);
        PostMessageW(window,FN_NOTICE,FN_RIGHT,0);
        pump_for(100);
        CHECK(pending==FN_RIGHT && pc_event()==FN_RIGHT);
        PostMessageW(window,FN_NOTICE,FN_LEFT,0);
        pump_for(100);
        CHECK(pending==FN_LEFT && pc_event()==FN_LEFT);
        CHECK(!canvas && pc_background());
        if(i==0) SendMessageW(window,TRAY_CALLBACK,0,MAKELPARAM(NIN_SELECT,1));
        if(i==1) SendMessageW(window,OPEN_DASHBOARD,0,0);
        if(i==2) tray_command(1);
        if(i==3) {
            tray_command(2);
            CHECK(pending==-1 && pc_event()==-1);
            break;
        }
        CHECK(IsWindowVisible(window) && !pc_background() && canvas && bits && pending==1);
        CHECK(KillTimer(window,1));
        SetTimer(window,1,1000,NULL);
    }
    puts("PASS: ASUS connected, close, tray idle, both Fn events, three reopen paths and quit.");
done:
    pc_close();
    return result;
}
