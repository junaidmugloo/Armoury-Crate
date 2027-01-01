#define COBJMACROS
#define UNICODE
#define _UNICODE
#include "sensors.c"
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <stdio.h>

enum { W=888, H=642, S=3 };
static HWND window;
static HDC canvas;
static HBITMAP bits, old_bits;
static HFONT fonts[48][2];
static int w,h,pending,focus,hover,down,displayed;
static int check_ticks;
static RECT zones[180];
static int order[180],count;
static COLORREF rgb(int c) {return RGB(c>>16,(c>>8)&255,c&255);}
#include "controls.c"
#include "osd.c"
void pc_box(int x,int y,int width,int height,int r,int color) {
    if (width<=0 || height<=0) return;
    HBRUSH b=CreateSolidBrush(rgb(color));
    HGDIOBJ old=SelectObject(canvas,b);
    RoundRect(canvas,x*S,y*S,(x+width)*S,(y+height)*S,r*2*S,r*2*S);
    SelectObject(canvas,old); DeleteObject(b);
}
void pc_line(int x,int y,int x2,int y2,int stroke,int color) {
    HPEN p=CreatePen(PS_SOLID,stroke*S,rgb(color));
    HGDIOBJ old=SelectObject(canvas,p);
    MoveToEx(canvas,x*S,y*S,NULL); LineTo(canvas,x2*S,y2*S);
    SelectObject(canvas,old); DeleteObject(p);
}
void pc_label(int x,int y,int size,int bold,int color,int align,const char* p,size_t n) {
    WCHAR buf[256];
    int len=MultiByteToWideChar(CP_UTF8,0,p,(int)n,buf,256);
    if (!len || size<1 || size>=48 || bold<0 || bold>1) return;
    HFONT *f=&fonts[size][bold];
    if (!*f) *f=CreateFontW(-size*S,0,0,0,bold?600:400,0,0,0,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,
        bold?L"Segoe UI Semibold":L"Segoe UI");
    HGDIOBJ old=SelectObject(canvas,*f);
    SetTextAlign(canvas,TA_TOP|(align==1?TA_CENTER:align==2?TA_RIGHT:TA_LEFT));
    SetTextColor(canvas,rgb(color)); TextOutW(canvas,x*S,y*S,buf,len);
    SelectObject(canvas,old);
}
int pc_button(int id,int x,int y,int width,int height) {
    if (count>=180 || id<=0 || id>=180) return 0;
    zones[id]=(RECT){x,y,x+width,y+height};
    order[count++]=id;
    return focus==id ? 2 : hover==id;
}
static int hit(int x,int y) {
    POINT pt={x*W/w,y*H/h};
    for (int i=0;i<count;i++) if (PtInRect(&zones[order[i]],pt)) return order[i];
    return 0;
}
static void blit(HDC dst,int width,int height) {
    SetStretchBltMode(dst,HALFTONE); SetBrushOrgEx(dst,0,0,NULL);
    StretchBlt(dst,0,0,width,height,canvas,0,0,W*S,H*S,SRCCOPY);
}
static void snapshot(const char *path) {
    BITMAPINFO info={.bmiHeader={sizeof(BITMAPINFOHEADER),W,-H,1,32,BI_RGB}};
    BITMAPFILEHEADER head={0x4d42,54+W*H*4,0,0,54};
    void *ptr=NULL;
    HDC output=CreateCompatibleDC(canvas);
    HBITMAP dib=CreateDIBSection(canvas,&info,DIB_RGB_COLORS,&ptr,NULL,0);
    if (dib) {
        HGDIOBJ old=SelectObject(output,dib);
        blit(output,W,H); GdiFlush();
        FILE *out=fopen(path,"wb");
        if(out){fwrite(&head,14,1,out);fwrite(&info,40,1,out);fwrite(ptr,4,W*H,out);fclose(out);}
        SelectObject(output,old);DeleteObject(dib);
    }
    DeleteDC(output);
}
void pc_present(void) {
    if (check_only) {
        static const char *files[]={".build/preview.bmp",".build/lighting.bmp",".build/device.bmp",".build/profiles.bmp",".build/tools.bmp",".build/fn.bmp"};
        if(check_ticks>=5 && check_ticks<=10) snapshot(files[check_ticks-5]);
        return;
    }
    if (!displayed) {displayed=1;ShowWindow(window,SW_SHOWNORMAL);}
    InvalidateRect(window,NULL,FALSE); UpdateWindow(window);
}
static LRESULT CALLBACK proc(HWND win,UINT msg,WPARAM wp,LPARAM lp) {
    int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
    switch(msg) {
    case WM_NCHITTEST: {
        POINT pt={x,y}; ScreenToClient(win,&pt);
        if (pt.y>=0 && pt.y<h*55/H && !hit(pt.x,pt.y)) return HTCAPTION;
        return HTCLIENT;
    }
    case WM_NCLBUTTONDBLCLK: return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint; HDC dst=BeginPaint(win,&paint);
        if(canvas) blit(dst,w,h);
        EndPaint(win,&paint); return 0;
    }
    case FN_STATUS:fn_status=(int)wp; return 0;
    case FN_NOTICE:fn_event((int)wp,(int)lp);return 0;
    case WM_POWERBROADCAST:
        if(wp==PBT_POWERSETTINGCHANGE && lp) {
            POWERBROADCAST_SETTING *s=(POWERBROADCAST_SETTING*)lp;
            if(IsEqualGUID(&s->PowerSetting,&brightness_setting) && s->DataLength==sizeof(DWORD)) {
                DWORD value;memcpy(&value,s->Data,sizeof(value));
                if(value<=100) {
                    if(panel_level>=0 && panel_level!=(int)value) show_toast(FN_PANEL,value);
                    panel_level=value;
                }
            }
            return TRUE;
        }
        if(!IsIconic(win) || deadline) pending=1;
        return TRUE;
    case WM_TIMER:
        if(wp==FN_DELAY) {
            KillTimer(win,FN_DELAY);
            fn_level=pc_capability(1);
            show_toast(delayed_key,fn_level);
            return 0;
        }
        // Fall through for the dashboard refresh timer.
    case WM_DISPLAYCHANGE:
        if (!IsIconic(win) || deadline) pending=1;
        return TRUE;
    case WM_SIZE:
        if (wp==SIZE_MINIMIZED) release_gpu();
        else if (displayed) pending=1;
        return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT track={sizeof(track),TME_LEAVE,win,0};
        TrackMouseEvent(&track);
        int id=hit(x,y);
        SetCursor(LoadCursor(NULL,id?IDC_HAND:IDC_ARROW));
        if (id!=hover) {hover=id;pending=2;}
        return 0;
    }
    case WM_MOUSELEAVE:hover=0;pending=2;return 0;
    case WM_LBUTTONDOWN:down=hit(x,y); SetCapture(win);return 0;
    case WM_LBUTTONUP:{
        int id=hit(x,y);
        ReleaseCapture(); focus=0;
        if(down && down==id) pending=down;
        down=0;return 0;
    }
    case WM_KEYDOWN:
        if (wp==VK_ESCAPE && deadline) pending=32;
        if ((wp==VK_SPACE || wp==VK_RETURN) && focus && !(lp&(1<<30))) pending=focus;
        if (wp==VK_TAB && count) {
            int i=0;
            while(i<count && order[i]!=focus) i++;
            int back=GetKeyState(VK_SHIFT)<0;
            focus=order[(i==count ? (back?count-1:0) : (i+count+(back?-1:1))%count)];
            pending=2;
        }
        return 0;
    case WM_CLOSE:pending=-1;return 0;
    case WM_QUERYENDSESSION:revert();return TRUE;
    }
    return DefWindowProcW(win,msg,wp,lp);
}
int pc_open(void) {
    int argc=0;
    LPWSTR *args=CommandLineToArgvW(GetCommandLineW(),&argc);
    check_only=args && argc==2 && !wcscmp(args[1],L"--check");
    LocalFree(args);
    if(!check_only){
        SetProcessDPIAware();
        HWND other=FindWindowW(L"ArmoryLiteDashboard2",NULL);
        if(other) {ShowWindow(other,SW_RESTORE);SetForegroundWindow(other);return 0;}
        HINSTANCE inst=GetModuleHandle(NULL);
        WNDCLASSW cls={.lpfnWndProc=proc,.hInstance=inst,.hCursor=LoadCursor(NULL,IDC_ARROW),
            .hIcon=LoadIcon(inst,MAKEINTRESOURCE(1)),.lpszClassName=L"ArmoryLiteDashboard2"};
        RECT area={0};
        SystemParametersInfo(SPI_GETWORKAREA,0,&area,0);
        int scale=min((int)GetDpiForSystem(),min((area.right-area.left-16)*96/W,(area.bottom-area.top-16)*96/H));
        w=W*scale/96; h=H*scale/96;
        if (!RegisterClassW(&cls)) return 0;
        window=CreateWindowExW(WS_EX_APPWINDOW,cls.lpszClassName,L"Armory Lite",
            WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX,(area.left+area.right-w)/2,(area.top+area.bottom-h)/2,
            w,h,NULL,NULL,inst,NULL);
        if(!window) return 0;
        int rounding=2;
        DwmSetWindowAttribute(window,33,&rounding,sizeof rounding);
        start_osd(inst);
        SetTimer(window,1,1000,NULL);
    }
    if(check_only && (!check_encoders() || !toast_info(197,2) || bar!=2 || bar_max!=3 ||
        !toast_info(174,0) || toast_info(999,0) || !toast_info(FN_PANEL,67) || bar_max!=100)) ExitProcess(3);
    HDC dc=GetDC(NULL);
    canvas=CreateCompatibleDC(dc); bits=CreateCompatibleBitmap(dc,W*S,H*S);
    ReleaseDC(NULL,dc);
    if(!canvas || !bits) return 0;
    old_bits=SelectObject(canvas,bits);
    SetBkMode(canvas,TRANSPARENT);
    SelectObject(canvas,GetStockObject(NULL_PEN));
    return 1;
}
int pc_event(void) {
    if (check_only) {
        if (check_ticks>=10) return -1;
        count=0; check_ticks++;
        if(check_ticks>5) return 40+check_ticks-5;
        Sleep(1000); return 1;
    }
    MSG m;
    while (!pending) {
        if (GetMessageW(&m,NULL,0,0)<=0) return -1;
        TranslateMessage(&m);DispatchMessageW(&m);
        if(deadline && !pc_read(12) && pending!=-1) pending=32;
    }
    int event=pending;pending=0;
    if(event==focus && focus) {
        int valid=0;
        for (int i=0;i<count;i++) if(order[i]==focus) valid=1;
        if (!valid) event=2;
    }
    if(event>=40 && event<=45){focus=0;hover=0;}
    count=0;
    if(event==31 || event==32 || (event>=20 && event<=22)) focus=0;
    return event;
}
void pc_action(int id) {
    if(check_only) return;
    if(id==6) ShowWindow(window,SW_MINIMIZE);
    if(id==8 || id==9) ShellExecuteW(NULL,L"open",id==8?L"ms-settings:powersleep":L"ms-settings:display-advanced",NULL,NULL,SW_SHOWNORMAL);
}
void pc_close(void) {
    stop_osd();
    revert();release_gpu();
    if(nv) FreeLibrary(nv);
    SelectObject(canvas,old_bits);DeleteObject(bits);DeleteDC(canvas);
    for(int i=0;i<48;i++) for(int j=0;j<2;j++) if(fonts[i][j]) DeleteObject(fonts[i][j]);
    if (window) DestroyWindow(window);
}
