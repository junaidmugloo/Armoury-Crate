// Sample a tiny grid on the primary monitor and discard it on each tick.
// Do not put this mode into the automatic profile or Fn rotation.
#define SCREEN_TIMER 9
static struct {
    int active,previous,base,speed,color,sent,error;
    ULONGLONG retry;
} sync_light;
static int dominant_color(const DWORD *pixels,int n) {
    // Group by hue so complementary colors do not average to gray.
    int weights[13]={0},sums[13][3]={{0}},winner=0;
    for(int i=0;i<n;i++) {
        int r=(pixels[i]>>16)&255,g=(pixels[i]>>8)&255,b=pixels[i]&255;
        int hi=max(r,max(g,b)),lo=min(r,min(g,b)),range=hi-lo;
        if(hi<22) continue;
        int bin=12;
        if(range>18) {
            double h=(hi==r?(g-b)/(double)range:hi==g?2+(b-r)/(double)range:4+(r-g)/(double)range);
            bin=((int)((h+6)*2+.5))%12;
        }
        int weight=bin==12?10:range+30;
        weights[bin]+=weight;
        sums[bin][0]+=r*weight;sums[bin][1]+=g*weight;sums[bin][2]+=b*weight;
        if(weights[bin]>weights[winner]) winner=bin;
    }
    int w=weights[winner];
    if(!w) return 0x020203;
    int r=sums[winner][0]/w,g=sums[winner][1]/w,b=sums[winner][2]/w;
    return (r<<16)|(g<<8)|b;
}
static int sample_display(void) {
    enum {COLS=40,ROWS=24};
    HDC desktop=GetDC(NULL);
    if(!desktop) return -1;
    HDC dst=CreateCompatibleDC(desktop);
    BITMAPINFO info={.bmiHeader={sizeof(BITMAPINFOHEADER),COLS,-ROWS,1,32,BI_RGB}};
    DWORD *data=NULL;
    HBITMAP thumb=CreateDIBSection(desktop,&info,DIB_RGB_COLORS,(void**)&data,NULL,0);
    int result=-1;
    if(dst && thumb && data) {
        HGDIOBJ original=SelectObject(dst,thumb);
        SetStretchBltMode(dst,COLORONCOLOR);
        if(StretchBlt(dst,0,0,COLS,ROWS,desktop,0,0,GetSystemMetrics(SM_CXSCREEN),
                      GetSystemMetrics(SM_CYSCREEN),SRCCOPY)) {
            GdiFlush();
            result=dominant_color(data,COLS*ROWS);
        }
        SelectObject(dst,original);
    }
    if(thumb) DeleteObject(thumb);
    if(dst) DeleteDC(dst);
    ReleaseDC(NULL,desktop);
    return result;
}
static void screen_tick(void) {
    if(check_only || !sync_light.active || GetTickCount64()<sync_light.retry) return;
    int next=sample_display();
    if(next<0) {sync_light.error=1;return;}
    int prev=sync_light.sent;
    int color=prev<0?next:mix(prev,next,60);
    int delta=0;
    for(int i=0;i<24;i+=8) delta+=abs(((color>>i)&255)-((prev>>i)&255));
    sync_light.color=color;
    sync_light.error=0;
    if(prev>=0 && delta<10) return;
    if(!set_rgb(0,0,color,1)) {
        sync_light.error=2;sync_light.retry=GetTickCount64()+2000;
    } else sync_light.sent=color;
}
static void screen_stop(int restore) {
    if(!sync_light.active) return;
    sync_light.active=0;
    KillTimer(window,SCREEN_TIMER);
    if(restore && sync_light.sent>=0 && !check_only && tuf_model())
        set_rgb(0,sync_light.previous,sync_light.base,sync_light.speed);
}
static int screen_start(int color,int speed) {
    if(check_only || !window || pc_capability(0)<0 || color<0 || color>0xffffff ||
        speed<0 || speed>2) return 0;
    if(sync_light.active) return 1;
    if(!SetTimer(window,SCREEN_TIMER,240,NULL)) return 0;
    music_stop(0);
    sync_light.active=1;
    sync_light.base=color;sync_light.speed=speed;
    sync_light.previous=last_effect>=0?last_effect:pc_selection(1);
    sync_light.sent=-1;sync_light.retry=0;
    screen_tick();
    return 1;
}
