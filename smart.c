#include <shlobj.h>
#define RULE_TIMER 10
static int smart_battery,auto_game;
static HANDLE game_process;
static struct {
    int kind,partial,old_power,old_hz,old_level,power,hz,level;
    int before[3],applied[3],lighting;
    WCHAR monitor[32];
} rule;

// A per-user shortcut is visible in the Windows Startup folder. No service.
static WCHAR startup_path[MAX_PATH];
static int startup_state(int toggle) {
    if(check_only) return 0;
    if(!*startup_path) {
        WCHAR folder[MAX_PATH];
        if(FAILED(SHGetFolderPathW(NULL,CSIDL_STARTUP,NULL,0,folder)) || wcslen(folder)>MAX_PATH-35) return 0;
        swprintf(startup_path,MAX_PATH,L"%ls\\Armory Lite Startup.lnk",folder);
    }
    int exists=GetFileAttributesW(startup_path)!=INVALID_FILE_ATTRIBUTES;
    if(!toggle) return exists;
    if(exists) return DeleteFileW(startup_path)!=0;
    WCHAR exe[MAX_PATH];
    DWORD len=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!len || len>=MAX_PATH) return 0;
    HRESULT hr=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    if(FAILED(hr) && hr!=RPC_E_CHANGED_MODE) return 0;
    IShellLinkW *link=NULL;
    IPersistFile *file=NULL;
    int ok=SUCCEEDED(CoCreateInstance(&CLSID_ShellLink,NULL,CLSCTX_INPROC_SERVER,
            &IID_IShellLinkW,(void**)&link)) &&
        SUCCEEDED(IShellLinkW_SetPath(link,exe)) &&
        SUCCEEDED(IShellLinkW_SetArguments(link,L"--tray")) &&
        SUCCEEDED(IShellLinkW_SetDescription(link,L"Start Armory Lite in the system tray")) &&
        SUCCEEDED(IShellLinkW_QueryInterface(link,&IID_IPersistFile,(void**)&file)) &&
        SUCCEEDED(IPersistFile_Save(file,startup_path,TRUE));
    if(file) IPersistFile_Release(file);
    if(link) IShellLinkW_Release(link);
    if(SUCCEEDED(hr)) CoUninitialize();
    return ok;
}
static void clear_game(void) {
    if(game_process) CloseHandle(game_process);
    game_process=NULL;
}
static int game_running(void) {
    WCHAR linked[MAX_PATH]={0},path[MAX_PATH]={0};
    DWORD n=sizeof(linked);
    if(RegGetValueW(HKEY_CURRENT_USER,config,L"Game1",RRF_RT_REG_SZ,NULL,linked,&n)) {
        clear_game();return 0;
    }
    if(game_process && WaitForSingleObject(game_process,0)!=WAIT_TIMEOUT) clear_game();
    if(!game_process) {
        DWORD pid=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        if(!pid || pid==GetCurrentProcessId()) return 0;
        game_process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
        if(!game_process) return 0;
    }
    n=MAX_PATH;
    if(!QueryFullProcessImageNameW(game_process,0,path,&n) || _wcsicmp(path,linked)) clear_game();
    return game_process!=NULL;
}
static void update_rule_timer(void) {
    if(smart_battery || auto_game || rule.kind) SetTimer(window,RULE_TIMER,1500,NULL);
    else KillTimer(window,RULE_TIMER);
}
static int target_rule(int ac,int battery,int game) {
    return ac==0 && battery?1:ac==1 && game?2:0;
}
static int switch_rate(int hz) {
    if(!preview(hz)) return 0;
    if(pc_change(3)) return 1;
    revert();return 0;
}
static int same_panel(void) {
    MONITORINFOEXW m={.cbSize=sizeof m};
    return GetMonitorInfoW(MonitorFromPoint((POINT){0,0},MONITOR_DEFAULTTOPRIMARY),(MONITORINFO*)&m)
        && !_wcsicmp(rule.monitor,m.szDevice);
}
// Restore only values still owned by the rule. Manual overrides win.
static void finish_rule(int *selection) {
    if(!rule.kind || check_only) return;
    if(rule.hz>0 && same_panel() && pc_read(8)==rule.hz) switch_rate(rule.old_hz);
    if(rule.power>=0 && pc_read(7)==rule.power) pc_change(rule.old_power);
    if(rule.level>=0 && pc_capability(1)==rule.level) pc_device(2,rule.old_level,0,0);
    if(rule.lighting && (!selection || !memcmp(selection,rule.applied,sizeof(rule.applied)))) {
        int *v=rule.before;
        // A software effect will be stopped at shutdown, so restore its base instead.
        if(!selection && v[0]>=4) v[0]=last_effect>=0?last_effect:pc_selection(1);
        if(pc_device(0,v[0],v[1],v[2]) && selection) memcpy(selection,v,sizeof(rule.before));
    }
    ZeroMemory(&rule,sizeof(rule));
}
static void begin_rule(int kind,int *selection) {
    rule.kind=kind;
    rule.level=rule.power=rule.hz=-1;
    rule.old_hz=pc_read(8);rule.old_power=pc_read(7);rule.old_level=pc_capability(1);
    int hz=kind==1?60:144,mode=kind==1?0:2;
    if(rule.old_hz!=hz) {
        if(rule.old_hz>0 && pc_read(hz)==1 && switch_rate(hz)) {
            rule.hz=hz;lstrcpynW(rule.monitor,primary,32);
        } else rule.partial=1;
    }
    if(rule.old_power!=mode) {
        if(rule.old_power>=0 && pc_change(mode)) rule.power=mode;
        else rule.partial=1;
    }
    int profile[5]={0};
    if(kind==2) {
        if(!pc_scene(0,0,profile,5)) {rule.partial=1;return;}
        if(pc_device(0,profile[0],profile[1],profile[2])) {
            memcpy(rule.before,selection,sizeof(rule.before));
            memcpy(rule.applied,profile,sizeof(rule.applied));
            memcpy(selection,profile,sizeof(rule.applied));rule.lighting=1;
        } else rule.partial=1;
    }
    int level=kind==1?min(1,rule.old_level):profile[3];
    if(rule.old_level<0) rule.partial=1;
    else if(level!=rule.old_level) {
        if(pc_device(2,level,0,0)) rule.level=level;
        else rule.partial=1;
    }
}
int pc_rules(int *selection,size_t len) {
    if(check_only || deadline || len!=3) return 0;
    int ac=pc_read(4);
    if(ac<0 && ((rule.kind==1 && smart_battery) || (rule.kind==2 && auto_game))) return 0;
    int next=target_rule(ac,smart_battery,auto_game && ac==1 && game_running());
    if(next==rule.kind) return 0;
    finish_rule(selection);
    if(next) begin_rule(next,selection);
    update_rule_timer();
    return 1;
}
int pc_smart(int id) {
    if(check_only) return 0;
    switch(id) {
    case 0:return sync_light.active;
    case 1:return smart_battery;
    case 2:return auto_game;
    case 3:return startup_state(0);
    case 4:return hud.win!=NULL;
    case 5:return rule.kind;
    case 6:return sync_light.color;
    case 7:return hud.thread!=NULL || hud.helper_ready;
    case 8:return rule.partial;
    case 9:return sync_light.error;
    case 10:screen_stop(1);return sync_light.previous;
    case 11:
        smart_battery=!smart_battery;
        remember(L"SmartBattery",smart_battery);update_rule_timer();return 1;
    case 12:
        if(!auto_game && !pc_game(0,0)) return 0;
        auto_game=!auto_game;
        if(!auto_game) clear_game();
        remember(L"AutoGaming",auto_game);update_rule_timer();return 1;
    case 13:return startup_state(1);
    case 14:if(hud.win) {hud_stop();return 1;} return hud_start();
    case 15:rule.lighting=0;return 1;
    case 16:return hud.win && !hud.helper && hud.trace_error==ERROR_ACCESS_DENIED;
    case 17:return request_fps();
    default:return 0;
    }
}
