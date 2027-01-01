// ASUS System Control Interface for FX506HC. Do not expose arbitrary device writes.
#include <windows.h>
#include <string.h>
enum { RGB_ZONE=0x100056, BACKLIGHT=0x50021, STATES=0x100057, THERMAL=0x120075,
       CHARGE=0x120057, GPU_ECO=0x90020, EXT_DISPLAY=0x90030 };
static int tuf_model(void) {
    WCHAR board[128]={0};
    DWORD len=sizeof(board);
    return RegGetValueW(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\BIOS",L"BaseBoardProduct",
        RRF_RT_REG_SZ,NULL,board,&len)==ERROR_SUCCESS && !lstrcmpiW(board,L"FX506HC");
}
static int request_asus(DWORD id, const void *payload, DWORD size) {
    if (size>6 || (payload && check_only)) return -1;
    HANDLE h=CreateFileW(L"\\\\.\\ATKACPI",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                         NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (h==INVALID_HANDLE_VALUE) return -1;
    DWORD packet[5]={payload ? 0x53564544 : 0x53545344,4+size,id,0,0};
    DWORD out[4]={0}, bytes=0;
    if (payload) memcpy(packet+3,payload,size);
    BOOL ok=DeviceIoControl(h,0x22240c,packet,12+size,out,sizeof out,&bytes,NULL);
    CloseHandle(h);
    if (!ok || bytes<4) return -1;
    if (payload) return (int)out[0];
    return (out[0] & 0x10000) ? (int)(out[0]&0xffff) : -1;
}
static int state_of(DWORD id) {return request_asus(id,NULL,4);}
static int write_setting(DWORD id,DWORD value) {
    return state_of(id)>=0 && request_asus(id,&value,sizeof value)==1;
}
static int available_gpu(void) {
    int state=state_of(GPU_ECO);
    return state==0 || state==1 ? state : -1;
}
int pc_capability(int id) {
    if (!tuf_model()) return -1;
    switch(id) {
    case 0:return state_of(RGB_ZONE);
    case 1:{int b=state_of(BACKLIGHT);return b<0 ? -1 : (b&3);}
    case 2:return state_of(STATES);
    case 3:return state_of(THERMAL);
    case 4:return state_of(CHARGE);
    case 5:return available_gpu();
    default:return -1;
    }
}
static int color_packet(BYTE out[6],int persist,int mode,int color,int speed) {
    if (mode<0 || mode>3 || speed<0 || speed>2 || color<0 || color>0xffffff) return 0;
    out[0]=persist ? 0xb4 : 0xb3;
    out[1]=(BYTE)mode;
    out[2]=(BYTE)(color>>16);
    out[3]=(BYTE)(color>>8);
    out[4]=(BYTE)color;
    out[5]=(BYTE)(0xe1+10*speed);
    return 1;
}
static int set_rgb(int persist,int mode,int color,int speed) {
    BYTE buf[6];
    if(!color_packet(buf,persist,mode,color,speed) || state_of(RGB_ZONE)<0) return 0;
    return request_asus(RGB_ZONE,buf,6)==1;
}
static int set_states(int mask) {
    if(mask<0 || mask>15) return 0;
    DWORD flags=0;
    for(int i=0;i<4;i++) if(mask&(1<<i)) flags|=3u<<(2*i);
    return write_setting(STATES,0x1bd|(flags<<16));
}
