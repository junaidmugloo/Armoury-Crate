// Standalone checks. No hardware setting changes, actual screen capture or startup registration.
#include "native.c"
#define CHECK(x) do { if(!(x)) {fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;} } while(0)
static int shortcut_test(void) {
    // Exercise the exact shortcut writer only inside the temporary build directory.
    WCHAR test[MAX_PATH],exe[MAX_PATH],dest[MAX_PATH],args[MAX_PATH];
    swprintf(test,MAX_PATH,L".build\\shortcut-check-%lu.lnk",GetCurrentProcessId());
    CHECK(GetFullPathNameW(test,MAX_PATH,startup_path,NULL)<MAX_PATH);
    CHECK(!startup_state(0) && startup_state(1) && startup_state(0));
    CHECK(SUCCEEDED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)));
    IShellLinkW *link=NULL;
    IPersistFile *file=NULL;
    CHECK(SUCCEEDED(CoCreateInstance(&CLSID_ShellLink,NULL,CLSCTX_INPROC_SERVER,&IID_IShellLinkW,(void**)&link)));
    CHECK(SUCCEEDED(IShellLinkW_QueryInterface(link,&IID_IPersistFile,(void**)&file)));
    CHECK(SUCCEEDED(IPersistFile_Load(file,startup_path,STGM_READ)));
    CHECK(SUCCEEDED(IShellLinkW_GetArguments(link,args,MAX_PATH)) && !wcscmp(args,L"--tray"));
    CHECK(SUCCEEDED(IShellLinkW_GetPath(link,dest,MAX_PATH,NULL,0)));
    CHECK(GetModuleFileNameW(NULL,exe,MAX_PATH)>0 && !_wcsicmp(exe,dest));
    IPersistFile_Release(file);IShellLinkW_Release(link);CoUninitialize();
    CHECK(startup_state(1) && !startup_state(0));
    return 0;
}
int main(int argc,char **argv) {
    DWORD sample[]={0,0xeeeeee,0x0000ff,0xff0000,0xe80000};
    CHECK(dominant_color(sample,5)==0xf30000);
    CHECK(dominant_color(sample,1)==0x020203);
    CHECK(dominant_color(sample+1,1)==0xeeeeee);
    CHECK(dominant_color(sample+2,1)==0x0000ff);
    CHECK(target_rule(0,1,1)==1 && target_rule(1,1,1)==2 && target_rule(1,1,0)==0);
    CHECK(target_rule(0,0,1)==0 && target_rule(-1,1,1)==0);
    check_only=1;
    for(int i=10;i<=15;i++) CHECK(!pc_smart(i));
    CHECK(!screen_start(255,1) && !hud_start());
    check_only=0;
    EVENT_RECORD e={0};
    e.EventHeader.ProviderId=dxgi_provider;e.EventHeader.EventDescriptor.Id=42;
    e.EventHeader.ProcessId=6;
    hud.target=7;frame_event(&e);CHECK(!hud.frames);
    e.EventHeader.ProcessId=7;frame_event(&e);CHECK(hud.frames==1);
    DWORD fields[3]={0,0,1};e.UserData=fields;e.UserDataLength=sizeof(fields);
    frame_event(&e);CHECK(hud.frames==1);
    hud.target=hud.frames=0;
    CHECK(!shortcut_test());
    puts("PASS: hue groups, battery/game priority, read-only guards, FPS filtering, scratch startup shortcut.");
    if(argc==2 && !strcmp(argv[1],"--overlay")) {
        window=CreateWindowExW(0,L"STATIC",NULL,0,0,0,0,0,HWND_MESSAGE,NULL,GetModuleHandleW(NULL),NULL);
        CHECK(window);
        load_theme();
        HWND current=GetForegroundWindow();
        CHECK(hud_start());
        printf("Frame session status=%lu\n",hud.trace_error);
        UpdateWindow(hud.win);
        Sleep(1050);hud_tick();UpdateWindow(hud.win);
        printf("Visible=%d, no focus=%d, CPU=%d GPU=%d RAM=%d temp=%d ETW session=%d\n",
               IsWindowVisible(hud.win),current==GetForegroundWindow(),hud.stats[0],hud.stats[1],
               hud.stats[2],hud.stats[3],hud.thread!=NULL);
        int ok=IsWindowVisible(hud.win) && GetForegroundWindow()!=hud.win && hud.stats[2]>=0;
        hud_stop();
        CHECK(ok && !hud.thread && !hud.win && !hud.session);
        DestroyWindow(window);
    }
    return 0;
}
