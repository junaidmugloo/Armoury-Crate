// Standalone Windows integration check. Runs the real listener and briefly
// displays a test toast. Never sends a hardware command or changes preferences.
#include "native.c"
static void pump(DWORD duration) {
    ULONGLONG until=GetTickCount64()+duration;
    while(GetTickCount64()<until) {
        MSG m;
        while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)) DispatchMessageW(&m);
        Sleep(10);
    }
}
int main(void) {
    SetProcessDPIAware();
    HINSTANCE inst=GetModuleHandleW(NULL);
    WNDCLASSW cls={.lpfnWndProc=proc,.hInstance=inst,.lpszClassName=L"ArmoryLiteFnCheck"};
    if(!RegisterClassW(&cls)) return 2;
    window=CreateWindowExW(0,cls.lpszClassName,NULL,0,0,0,0,0,HWND_MESSAGE,NULL,inst,NULL);
    if(!window) return 3;
    start_osd(inst);
    for(int i=0;i<80 && !fn_status;i++) pump(100);
    printf("ASUS subscription=%d (1=connected), backlight=%d, panel notifications=%d\n",fn_status,fn_level,panel_notify!=NULL);
    HWND before=GetForegroundWindow();
    PostMessageW(window,FN_NOTICE,FN_TEST,0);
    pump(250);
    int visible=IsWindowVisible(toast);
    int nofocus=GetForegroundWindow()==before && GetForegroundWindow()!=toast;
    int shown=caption && !lstrcmpW(caption,L"Fn popups are on");
    pump(1900);
    int gone=!IsWindowVisible(toast);
    printf("shown=%d, visible=%d, kept focus=%d, auto-hidden=%d\n",shown,visible,nofocus,gone);
    stop_osd();
    DestroyWindow(window);
    return (shown && visible && nofocus && gone && fn_status==1) ? 0 : 1;
}
