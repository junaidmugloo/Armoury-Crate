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
#include "theme.c"
#include "controls.c"
#include "osd.c"
#include "hud.c"
#include "smart.c"
#define TRAY_CALLBACK (WM_APP+73)
#define OPEN_DASHBOARD (WM_APP+74)
static UINT taskbar_created;
static int in_tray;
static NOTIFYICONDATAW tray;
int pc_background(void) { return in_tray; }
static const WCHAR *tray_tip(void) {
    return sync_light.active?L"Armory Lite - Screen Sync active":
        music.active?L"Armory Lite - Equalizer active":L"Armory Lite - Fn shortcuts active";
}

static void free_canvas(void) {
    if(canvas && old_bits) SelectObject(canvas,old_bits);
    if(bits) DeleteObject(bits);
    if(canvas) DeleteDC(canvas);
    canvas=NULL;bits=old_bits=NULL;
    for(int i=0;i<48;i++) for(int j=0;j<2;j++) if(fonts[i][j]) {
        DeleteObject(fonts[i][j]);fonts[i][j]=NULL;
    }
}
static int create_canvas(void) {
    HDC dc=GetDC(NULL);
    canvas=CreateCompatibleDC(dc); bits=CreateCompatibleBitmap(dc,W*S,H*S);
    ReleaseDC(NULL,dc);
    if(!canvas || !bits) {free_canvas();return 0;}
    old_bits=SelectObject(canvas,bits);
    SetBkMode(canvas,TRANSPARENT);
    SelectObject(canvas,GetStockObject(NULL_PEN));
    return 1;
}
static int add_tray(void) {
    tray=(NOTIFYICONDATAW){.cbSize=sizeof(tray),.hWnd=window,.uID=1,
        .uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP|NIF_SHOWTIP,.uCallbackMessage=TRAY_CALLBACK,
        .hIcon=LoadIconW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(1))};
    lstrcpyW(tray.szTip,tray_tip());
    if(!Shell_NotifyIconW(NIM_ADD,&tray)) return 0;
    tray.uVersion=NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION,&tray);
    return 1;
}
static int close_dashboard(void) {
    if(in_tray) return 1;
    if(!add_tray()) {
        MessageBoxW(window,L"Windows could not add the tray icon. The dashboard will stay open.",
                    L"Armory Lite",MB_OK|MB_ICONWARNING);
        return 0;
    }
    in_tray=1;
    KillTimer(window,1);
    ShowWindow(window,SW_HIDE);
    revert();
    last_total=last_idle=0;
    release_gpu();
    free_canvas();
    focus=hover=down=count=0;
    return 1;
}
static void open_dashboard(void) {
    if(in_tray) {
        if(!create_canvas()) {
            MessageBoxW(NULL,L"Could not reopen the dashboard. Quit Armory Lite from the tray and try again.",
                        L"Armory Lite",MB_OK|MB_ICONWARNING);
            return;
        }
        Shell_NotifyIconW(NIM_DELETE,&tray);
        in_tray=0;
        load_theme();
        SetTimer(window,1,1000,NULL);
        pending=1;
    }
    ShowWindow(window,SW_RESTORE);
    SetForegroundWindow(window);
}
static void tray_command(int choice) {
    if(choice==1) open_dashboard();
    if(choice==2) pending=-1;
    if(choice==3 && music.active) pending=142;
    if(choice==4 && sync_light.active) pending=146;
    if(choice==5) pending=150;
}
static void tray_menu(POINT pt) {
    HMENU menu=CreatePopupMenu();
    if(!menu) return;
    AppendMenuW(menu,MF_STRING,1,L"Open Armory Lite");
    if(music.active) AppendMenuW(menu,MF_STRING,3,L"Stop equalizer");
    if(sync_light.active) AppendMenuW(menu,MF_STRING,4,L"Stop Screen Sync");
    AppendMenuW(menu,MF_STRING,5,hud.win?L"Hide gaming overlay":L"Show gaming overlay");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING,2,L"Quit Armory Lite");
    SetMenuDefaultItem(menu,1,FALSE);
    if(pt.x==-1 && pt.y==-1) GetCursorPos(&pt);
    SetForegroundWindow(window);
    int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,
                              pt.x,pt.y,0,window,NULL);
    DestroyMenu(menu);
    PostMessageW(window,WM_NULL,0,0);
    tray_command(choice);
}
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
        static const char *files[]={".build/preview.bmp",".build/lighting.bmp",".build/device.bmp",".build/profiles.bmp",".build/tools.bmp",".build/fn.bmp",".build/smart.bmp"};
        if(check_ticks>=5 && check_ticks<=11) snapshot(files[check_ticks-5]);
        return;
    }
    if (!displayed) {displayed=1;ShowWindow(window,SW_SHOWNORMAL);}
    InvalidateRect(window,NULL,FALSE); UpdateWindow(window);
}
static LRESULT CALLBACK proc(HWND win,UINT msg,WPARAM wp,LPARAM lp) {
    int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
    if(taskbar_created && msg==taskbar_created && in_tray) {
        if(!add_tray()) open_dashboard();
        return 0;
    }
    switch(msg) {
    case WM_SETTINGCHANGE:case WM_THEMECHANGED:case WM_SYSCOLORCHANGE:case WM_DWMCOLORIZATIONCOLORCHANGED:
        load_theme();
        if(toast) InvalidateRect(toast,NULL,FALSE);
        if(!in_tray && displayed && !pending) pending=2;
        break;
    case OPEN_DASHBOARD:open_dashboard();return 0;
    case TRAY_CALLBACK:
        if(in_tray) {
            UINT action=LOWORD(lp);
            if(action==NIN_SELECT || action==NIN_KEYSELECT || action==WM_LBUTTONUP) open_dashboard();
            else if(action==WM_CONTEXTMENU || action==WM_RBUTTONUP)
                tray_menu((POINT){GET_X_LPARAM(wp),GET_Y_LPARAM(wp)});
        }
        return 0;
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
        if(!in_tray && (!IsIconic(win) || deadline)) pending=1;
        return TRUE;
    case WM_TIMER:
        if(wp==HUD_TIMER) {hud_tick();return 0;}
        if(wp==RULE_TIMER) {
            if(!pending && !deadline) pending=160;
            return 0;
        }
        if(wp==SCREEN_TIMER) {
            int old=sync_light.color,err=sync_light.error;
            screen_tick();
            if(!in_tray && !IsIconic(win) && !pending && (old!=sync_light.color || err!=sync_light.error))
                for(int i=0;i<count;i++) if(order[i]==146) {pending=2;break;}
            return 0;
        }
        if(wp==EQ_TIMER) {
            int before=pc_audio(14),previous_color=music.color;
            music_tick();
            if(!in_tray && !IsIconic(win) && !pending && music.active &&
               (before==1 || before!=pc_audio(14) || previous_color!=music.color)) {
                // Repaint only when the spectrum is actually visible.
                for(int i=0;i<count;i++) if(order[i]==79) {pending=2;break;}
            }
            return 0;
        }
        if(wp==FN_DELAY) {
            KillTimer(win,FN_DELAY);
            fn_level=pc_capability(1);
            show_toast(delayed_key,fn_level);
            return 0;
        }
        // Fall through for the dashboard refresh timer.
    case WM_DISPLAYCHANGE:
        if (!in_tray && (!IsIconic(win) || deadline)) pending=1;
        return TRUE;
    case WM_SIZE:
        if (wp==SIZE_MINIMIZED) release_gpu();
        else if (displayed && !in_tray) pending=1;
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
    case WM_CLOSE:if(!in_tray) pending=4;return 0;
    case WM_QUERYENDSESSION:revert();return TRUE;
    case WM_ENDSESSION:if(wp) pending=-1;return 0;
    }
    return DefWindowProcW(win,msg,wp,lp);
}
int pc_open(void) {
    int argc=0;
    LPWSTR *args=CommandLineToArgvW(GetCommandLineW(),&argc);
    check_only=args && argc==2 && !wcscmp(args[1],L"--check");
    int quiet=args && argc==2 && !wcscmp(args[1],L"--tray");
    int fps_only=args && argc==2 && !wcscmp(args[1],L"--fps");
    LocalFree(args);
    if(fps_only) return fps_helper();
    if(!check_only){
        SetProcessDPIAware();
        HWND other=FindWindowW(L"ArmoryLiteDashboard2",NULL);
        if(other) {
            DWORD pid=0;
            GetWindowThreadProcessId(other,&pid);
            AllowSetForegroundWindow(pid);
            if(!quiet) PostMessageW(other,OPEN_DASHBOARD,0,0);
            return 0;
        }
        taskbar_created=RegisterWindowMessageW(L"TaskbarCreated");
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
        smart_battery=recall(L"SmartBattery",0)==1;
        auto_game=recall(L"AutoGaming",0)==1;
        update_rule_timer();
        if(quiet && close_dashboard()) {displayed=1;return 1;}
        SetTimer(window,1,1000,NULL);
    } else load_theme();
    if(check_only && (!check_encoders() || !toast_info(197,2) || bar!=2 || bar_max!=3 ||
        !toast_info(174,0) || toast_info(999,0) || !toast_info(FN_PANEL,67) || bar_max!=100)) ExitProcess(3);
    return create_canvas();
}
int pc_event(void) {
    if (check_only) {
        if (check_ticks>=11) return -1;
        count=0; check_ticks++;
        if(check_ticks>5) return 40+check_ticks-5;
        Sleep(1000); return 1;
    }
    if(in_tray) {
        const WCHAR *tip=tray_tip();
        if(lstrcmpW(tray.szTip,tip)) {
            lstrcpyW(tray.szTip,tip);
            Shell_NotifyIconW(NIM_MODIFY,&tray);
        }
    }
    MSG m;
    while (!pending) {
        if (GetMessageW(&m,NULL,0,0)<=0) return -1;
        TranslateMessage(&m);DispatchMessageW(&m);
        if(deadline && !pc_read(12) && pending!=-1 && pending!=4) pending=32;
    }
    int event=pending;pending=0;
    if(event==4) return close_dashboard() ? 4 : 2;
    if(event==focus && focus) {
        int valid=0;
        for (int i=0;i<count;i++) if(order[i]==focus) valid=1;
        if (!valid) event=2;
    }
    if(event>=40 && event<=46){focus=0;hover=0;}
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
    revert();
    finish_rule(NULL);
    clear_game();
    hud_stop();
    screen_stop(1);
    music_stop(1);
    if(in_tray) Shell_NotifyIconW(NIM_DELETE,&tray);
    stop_osd();
    revert();release_gpu();
    if(nv) FreeLibrary(nv);
    free_canvas();
    if (window) DestroyWindow(window);
}
