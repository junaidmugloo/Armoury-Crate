// Keep these drawing roles in sync with palette.blood. Literal keyboard RGB
// values pass through unchanged, even if they equal one of the UI colors.
#include <math.h>
enum ThemeRole {
    UI_SURFACE,
    UI_CARD,
    UI_EDGE,
    UI_GRID,
    UI_INK,
    UI_MUTED,
    UI_DIM,
    UI_CONTROL,
    UI_HOVER,
    UI_DISABLED,
    UI_ACCENT,
    UI_ON_ACCENT,
    UI_HIGHLIGHT,
    UI_ACCENT_FILL,
    UI_GPU_LINE,
    UI_GPU_FILL,
    UI_GPU_BADGE,
    UI_GPU_HOVER,
    UI_GPU_INK,
    UI_RAM_LINE,
    UI_RAM_FILL,
    UI_SWITCH_KNOB,
    UI_TRACK,
    UI_CLOSE_HOVER,
    UI_ROLES
};
static int palette[UI_ROLES];
static int light_mode,windows_accent;
static COLORREF rgb(int c) {
    if(c<0 && c>=-UI_ROLES) c=palette[-c-1];
    return RGB(c>>16,(c>>8)&255,c&255);
}
static int mix(int a,int b,int percent) {
    int color=0;
    for(int shift=0;shift<=16;shift+=8) {
        int x=(a>>shift)&255,y=(b>>shift)&255;
        color|=((x*(100-percent)+y*percent+50)/100)<<shift;
    }
    return color;
}
static double linear_component(int channel) {
    double x=(channel&255)/255.0;
    return x<=0.04045 ? x/12.92 : pow((x+0.055)/1.055,2.4);
}
static double luminance(int c) {
    return .2126*linear_component(c>>16)+.7152*linear_component(c>>8)+.0722*linear_component(c);
}
static double contrast(int a,int b) {
    double x=luminance(a)+.05,y=luminance(b)+.05;
    return x>y ? x/y : y/x;
}
static void set_palette(int light,int accent) {
    int *p=palette;
    p[UI_SURFACE]=mix(light?0xf4f5f7:0x101114,accent,3);
    p[UI_CARD]=light?0xffffff:mix(0x191a1e,accent,4);
    p[UI_EDGE]=light?0xdadce1:0x33363e;
    p[UI_GRID]=light?0xebeef2:0x282c33;
    p[UI_INK]=light?0x191b20:0xf4f6fa;
    p[UI_MUTED]=light?0x535c69:0xb6bfce;
    p[UI_DIM]=light?0x737b87:0x8f99a8;
    p[UI_CONTROL]=mix(light?0xeff0f3:0x252830,accent,5);
    p[UI_HOVER]=mix(p[UI_CONTROL],light?0:0xffffff,8);
    p[UI_DISABLED]=light?0xf6f7f9:0x20232a;
    p[UI_ACCENT]=accent;
    p[UI_ON_ACCENT]=contrast(accent,0)>contrast(accent,0xffffff)?0:0xffffff;
    // Use the exact Windows selection color. Tint small labels independently.
    int highlight=accent;
    for(int weight=5;weight<=100 && contrast(highlight,p[UI_HOVER])<4.5;weight+=5)
        highlight=mix(accent,light?0:0xffffff,weight);
    p[UI_HIGHLIGHT]=highlight;
    p[UI_ACCENT_FILL]=mix(p[UI_CARD],highlight,22);
    p[UI_GPU_LINE]=light?0x007696:0x72d7ff;
    p[UI_GPU_FILL]=light?0xd3f1fa:0x233c50;
    p[UI_GPU_BADGE]=light?0xe2f4fa:0x22333e;
    p[UI_GPU_HOVER]=light?0xc9eaf6:0x304a5b;
    p[UI_GPU_INK]=light?0x045975:0x89dfff;
    p[UI_RAM_LINE]=light?0x7046bd:0xb9a1ff;
    p[UI_RAM_FILL]=light?0xece4ff:0x39314e;
    p[UI_SWITCH_KNOB]=light?0xffffff:0x10151d;
    p[UI_TRACK]=light?0x8b95a3:0x657080;
    p[UI_CLOSE_HOVER]=0xb5384a;
}
static void load_theme(void) {
    DWORD n=0,size=sizeof(n);
    const WCHAR *prefs=L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    light_mode=RegGetValueW(HKEY_CURRENT_USER,prefs,L"AppsUseLightTheme",RRF_RT_REG_DWORD,
                            NULL,&n,&size)==ERROR_SUCCESS ? n!=0 : luminance(rgb(GetSysColor(COLOR_WINDOW)))>.5;
    size=sizeof(n);
    BOOL opaque;
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\DWM",L"AccentColor",
                    RRF_RT_REG_DWORD,NULL,&n,&size)==ERROR_SUCCESS)
        windows_accent=rgb(n&0xffffff); // Windows stores this value in ABGR order.
    else if(SUCCEEDED(DwmGetColorizationColor(&n,&opaque))) windows_accent=n&0xffffff;
    else windows_accent=rgb(GetSysColor(COLOR_HIGHLIGHT));
    set_palette(light_mode,windows_accent);
    HIGHCONTRASTW hc={.cbSize=sizeof(hc)};
    if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) && (hc.dwFlags&HCF_HIGHCONTRASTON)) {
        int paper=rgb(GetSysColor(COLOR_WINDOW)),ink=rgb(GetSysColor(COLOR_WINDOWTEXT));
        int selected=rgb(GetSysColor(COLOR_HIGHLIGHT));
        for(int i=0;i<UI_ROLES;i++) palette[i]=paper;
        palette[UI_ACCENT]=palette[UI_CLOSE_HOVER]=selected;
        palette[UI_ON_ACCENT]=rgb(GetSysColor(COLOR_HIGHLIGHTTEXT));
        palette[UI_HOVER]=mix(paper,ink,15);
        palette[UI_INK]=palette[UI_MUTED]=palette[UI_EDGE]=palette[UI_DIM]=palette[UI_HIGHLIGHT]=
            palette[UI_GPU_LINE]=palette[UI_GPU_INK]=palette[UI_RAM_LINE]=palette[UI_TRACK]=ink;
    }
    if(window) {
        BOOL dark=!light_mode;
        DwmSetWindowAttribute(window,20,&dark,sizeof(dark));
    }
}
