#include <commdlg.h>
#include "asus.c"

static const WCHAR config[]=L"Software\\ArmoryLite";
static void remember(const WCHAR *key,DWORD n) {
    if(!check_only) RegSetKeyValueW(HKEY_CURRENT_USER,config,key,REG_DWORD,&n,sizeof n);
}
static int recall(const WCHAR *key,int fallback) {
    DWORD n=0,len=sizeof n;
    return RegGetValueW(HKEY_CURRENT_USER,config,key,RRF_RT_REG_DWORD,NULL,&n,&len) ? fallback : (int)n;
}
int pc_selection(int key) {
    if(check_only) return key==0 ? 255 : key==1 ? 0 : key==2 ? 1 : 2;
    switch(key) {
    case 0:return recall(L"Color",255)&0xffffff;
    case 1:return recall(L"Effect",0)&3;
    case 2:return min(recall(L"Speed",1)&3,2);
    default:return recall(L"Timing",2)&15;
    }
}
#include "equalizer.c"
#include "screen.c"
static int confirm(const WCHAR *message) {
    return !check_only && MessageBoxW(window,message,L"Armory Lite",MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)==IDYES;
}
static int gpu_mode(int eco) {
    if (available_gpu()<0) return 0;
    if (available_gpu()==eco) return 1;
    if (eco) {
        int ext=state_of(EXT_DISPLAY);
        if (GetSystemMetrics(SM_CMONITORS)>1 || ext<0 || (ext & (ext>>4) & 15)) return -2;
        if (!confirm(L"Eco turns off the NVIDIA GPU. Close games and GPU apps first and disconnect external displays. Switch to Eco now?")) return -1;
    } else if (!confirm(L"Turn on the NVIDIA GPU in Standard mode? This may increase battery use.")) return -1;
    release_gpu();
    if (!write_setting(GPU_ECO,eco)) return 0;
    return available_gpu()==eco ? 1 : 2;
}
int pc_device(int kind,int a,int b,int c) {
    if(check_only || !tuf_model()) return 0;
    switch(kind) {
    case 0:
        if(a==5) return screen_start(b,c);
        if(a==4) {
            if(!music_start(b,c)) return 0;
            screen_stop(0);
            return 1;
        }
        if(!set_rgb(0,a,b,c)) return 0;
        screen_stop(0);
        music_stop(0);
        last_effect=a;
        return 1;
    case 1:
        if(!set_rgb(1,a,b,c)) return 0;
        screen_stop(0);
        music_stop(0);
        last_effect=a;
        remember(L"Color",b);remember(L"Effect",a);remember(L"Speed",c);
        return 1;
    case 2:return a>=0 && a<=3 && write_setting(BACKLIGHT,0x80|a);
    case 3:
        if(!set_states(a)) return 0;
        remember(L"Timing",a);
        return 1;
    case 4:return a>=0 && a<=2 && (a!=1 || pc_read(4)==1) && write_setting(THERMAL,a);
    case 5:return (a==60 || a==80 || a==100) && write_setting(CHARGE,a);
    case 6:return (a==0 || a==1) ? gpu_mode(a) : 0;
    default:return 0;
    }
}
int pc_color(int current) {
    if(check_only) return current;
    static COLORREF colors[16];
    CHOOSECOLORW dlg={.lStructSize=sizeof(dlg),.hwndOwner=window,.rgbResult=rgb(current),
        .lpCustColors=colors,.Flags=CC_FULLOPEN|CC_RGBINIT};
    return ChooseColorW(&dlg) ? (int)rgb(dlg.rgbResult) : -1;
}
static int valid_scene(int *v) {
    BYTE buf[6];
    return color_packet(buf,0,v[0]==4?0:v[0],v[1],v[2]) && v[3]>=0 && v[3]<=3 && v[4]>=0 && v[4]<=2;
}
// Local, explicitly selected applications only. No command strings or auto-start.
static int local_program(WCHAR *path) {
    size_t n=wcslen(path);
    if(n<7 || path[1]!=L':' || path[2]!=L'\\' || _wcsicmp(path+n-4,L".exe")) return 0;
    WCHAR root[]={path[0],L':',L'\\',0};
    DWORD flags=GetFileAttributesW(path);
    return GetDriveTypeW(root)==DRIVE_FIXED && flags!=INVALID_FILE_ATTRIBUTES &&
        !(flags&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
int pc_game(int slot,int op) {
    if(check_only || slot<0 || slot>2) return 0;
    WCHAR name[]=L"Game1",path[MAX_PATH]={0};
    name[4]+=slot;
    DWORD bytes=sizeof(path);
    if(op==1) {
        OPENFILENAMEW f={.lStructSize=sizeof(f),.hwndOwner=window,.lpstrFile=path,.nMaxFile=MAX_PATH,
            .lpstrFilter=L"Game or app (*.exe)\0*.exe\0\0",.lpstrTitle=L"Link a game or app",
            .Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT};
        if (!GetOpenFileNameW(&f)) return -1;
        if (!local_program(path)) return 0;
        return !RegSetKeyValueW(HKEY_CURRENT_USER,config,name,REG_SZ,path,(DWORD)((wcslen(path)+1)*sizeof(WCHAR)));
    }
    if(op==3) return !RegDeleteKeyValueW(HKEY_CURRENT_USER,config,name);
    if(RegGetValueW(HKEY_CURRENT_USER,config,name,RRF_RT_REG_SZ,NULL,path,&bytes)) return 0;
    if(op==0) return 1;
    if(op!=2 || !local_program(path)) return 0;
    WCHAR prompt[MAX_PATH+100];
    swprintf(prompt,MAX_PATH+100,L"Launch this linked application and apply the profile?\n\n%ls",path);
    if(!confirm(prompt)) return -1;
    WCHAR dir[MAX_PATH];
    lstrcpynW(dir,path,MAX_PATH);
    *wcsrchr(dir,L'\\')=0;
    return (INT_PTR)ShellExecuteW(window,L"open",path,NULL,dir,SW_SHOWNORMAL)>32;
}
// Five integers per slot: effect, RGB, speed, brightness, Windows mode.
int pc_scene(int slot,int save,int *v,size_t len) {
    if (slot<0 || slot>2 || len!=5 || check_only) return 0;
    WCHAR name[]=L"Scene1";
    name[5]+=slot;
    DWORD bytes=5*sizeof(int);
    if(save) {
        if(!valid_scene(v)) return 0;
        return RegSetKeyValueW(HKEY_CURRENT_USER,config,name,REG_BINARY,v,bytes)==ERROR_SUCCESS;
    }
    int temp[5]={0};
    if(RegGetValueW(HKEY_CURRENT_USER,config,name,RRF_RT_REG_BINARY,NULL,temp,&bytes) ||
        bytes!=sizeof(temp) || !valid_scene(temp)) return 0;
    memcpy(v,temp,bytes);
    return 1;
}
static const WCHAR *settings[]={
    L"ms-settings:display",L"ms-settings:display-advanced",L"ms-settings:display-advancedgraphics",
    L"ms-settings:devices-touchpad",L"ms-settings:sound",L"ms-settings:privacy-microphone",
    L"ms-settings:gaming-gamemode",L"ms-settings:gaming-gamedvr",L"ms-settings:windowsupdate",
    L"ms-settings:bluetooth",L"ms-settings:network-wifi",L"ms-settings:startupapps",
    L"https://www.asus.com/supportonly/fx506hc/helpdesk_download/",
    L"https://www.asus.com/supportonly/armoury%20crate/helpdesk_download/",
    L"ms-settings:powersleep"
};
int pc_tool(int id) {
    if(check_only || id<0 || id>=(int)(sizeof(settings)/sizeof(*settings))) return 0;
    return (INT_PTR)ShellExecuteW(window,L"open",settings[id],NULL,NULL,SW_SHOWNORMAL)>32;
}
static int check_encoders(void) {
    BYTE p[6], expected[6]={0xb3,0,0,0,255,0xeb};
    int v[]={1,0x336699,2,3,1};
    if (!color_packet(p,0,0,255,1) || memcmp(p,expected,6) || !valid_scene(v)) return 0;
    if (!color_packet(p,1,3,0x123456,2) || p[0]!=0xb4 || p[1]!=3 || p[2]!=18 ||
        p[3]!=52 || p[4]!=86 || p[5]!=0xf5) return 0;
    return !color_packet(p,0,4,255,1) && !color_packet(p,0,0,-1,1) && !color_packet(p,0,0,0,3);
}
