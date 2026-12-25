#include <windows.h>
#include <dwmapi.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

enum {NONE=-1, RF=0, BT=1};
static const char *NAMES[2]={"2.4 GHz / USB","Bluetooth"};
static int mode=NONE, measuring=0, mMode=NONE;
static HANDLE lastDev, mDev;
static long sumX, sumY;
static int events, hz, peak[2];
static double dpi[2];
static char devId[128]="-", note[160]="Press F8 to start a DPI test";

static int classify(HANDLE h){
    char n[512]={0}; UINT sz=sizeof(n)-1;
    if(!h || GetRawInputDeviceInfoA(h,RIDI_DEVICENAME,n,&sz)==(UINT)-1) return NONE;
    for(char *p=n;*p;p++) *p=(char)toupper((unsigned char)*p);
    snprintf(devId,sizeof devId,"%.80s",strncmp(n,"\\\\?\\",4)?n:n+4);
    if(strstr(n,"{00001812")||strstr(n,"{00001124")||strstr(n,"BTH")) return BT;
    if(strstr(n,"VID_")) return RF;
    return NONE;
}

static int want[2], orig=10;
static int hist[60], sel[2]={-1,-1}, map[7]={0,1,2,3,4,5,6};
static void cfg(int save){
    char path[MAX_PATH]; GetModuleFileNameA(NULL,path,sizeof path);
    char *dot=strrchr(path,'.'); if(!dot) return; strcpy(dot,".ini");
    for(int i=0;i<7;i++){
        char k[8],v[8]; sprintf(k,"b%d",i);
        if(save){sprintf(v,"%d",map[i]);WritePrivateProfileStringA("map",k,v,path);}
        else{map[i]=GetPrivateProfileIntA("map",k,i,path); if(map[i]<0||map[i]>11) map[i]=i;}
    }
    for(int i=0;i<2;i++){
        const char *key=i?"bt":"rf";
        if(save){char v[16];sprintf(v,"%d",want[i]);WritePrivateProfileStringA("speed",key,v,path);}
        else want[i]=GetPrivateProfileIntA("speed",key,orig,path);
        if(want[i]<1||want[i]>20) want[i]=orig;
    }
}
static void apply(void){
    if(mode!=NONE) SystemParametersInfoA(SPI_SETMOUSESPEED,0,(PVOID)(INT_PTR)want[mode],0);
}

static void toggle(void){
    if(!measuring){measuring=1;sumX=sumY=0;mDev=NULL;mMode=NONE;
        strcpy(note,"Measuring: slide exactly 10 cm to the right, then press F8");return;}
    measuring=0;
    double c=labs(sumX);
    if(mMode==NONE||c<100){strcpy(note,"Too little movement. Press F8 and try again");return;}
    dpi[mMode]=c/(10.0/2.54);
    snprintf(note,sizeof note,"Saved for %s. Press F8 to test again",NAMES[mMode]);
}

static const char *SRC[7]={"Left button","Right button","Middle button","Back button","Forward button","Wheel up","Wheel down"};
static const char *DST[12]={"Left click","Right click","Middle click","Back","Forward","Scroll up","Scroll down","Double click","Copy","Paste","Enter","Disabled"};
static const double MULT[20]={.03125,.0625,.125,.25,.375,.5,.625,.75,.875,1,1.25,1.5,1.75,2,2.25,2.5,2.75,3,3.25,3.5};
static void key(WORD vk,WORD mod){
    INPUT in[4]={0}; int n=0;
    if(mod){in[n].type=INPUT_KEYBOARD;in[n++].ki.wVk=mod;}
    in[n].type=INPUT_KEYBOARD;in[n++].ki.wVk=vk;
    in[n].type=INPUT_KEYBOARD;in[n].ki.wVk=vk;in[n++].ki.dwFlags=KEYEVENTF_KEYUP;
    if(mod){in[n].type=INPUT_KEYBOARD;in[n].ki.wVk=mod;in[n++].ki.dwFlags=KEYEVENTF_KEYUP;}
    SendInput(n,in,sizeof(INPUT));
}
static void mouse(DWORD f,DWORD data){
    INPUT in={0}; in.type=INPUT_MOUSE; in.mi.dwFlags=f; in.mi.mouseData=data; SendInput(1,&in,sizeof in);
}
static void act(int t,int down,int up){
    static const DWORD D[5]={MOUSEEVENTF_LEFTDOWN,MOUSEEVENTF_RIGHTDOWN,MOUSEEVENTF_MIDDLEDOWN,MOUSEEVENTF_XDOWN,MOUSEEVENTF_XDOWN};
    static const DWORD U[5]={MOUSEEVENTF_LEFTUP,MOUSEEVENTF_RIGHTUP,MOUSEEVENTF_MIDDLEUP,MOUSEEVENTF_XUP,MOUSEEVENTF_XUP};
    DWORD x=t==3?XBUTTON1:t==4?XBUTTON2:0;
    if(t<5){if(down)mouse(D[t],x); if(up)mouse(U[t],x); return;}
    if(!down) return;
    if(t==5) mouse(MOUSEEVENTF_WHEEL,WHEEL_DELTA);
    else if(t==6) mouse(MOUSEEVENTF_WHEEL,(DWORD)-WHEEL_DELTA);
    else if(t==7){for(int i=0;i<2;i++){mouse(D[0],0);mouse(U[0],0);}}
    else if(t==8) key('C',VK_CONTROL);
    else if(t==9) key('V',VK_CONTROL);
    else if(t==10) key(VK_RETURN,0);
}
static LRESULT CALLBACK hook(int n,WPARAM wp,LPARAM lp){
    MSLLHOOKSTRUCT *m=(MSLLHOOKSTRUCT*)lp;
    if(n==HC_ACTION&&!(m->flags&LLMHF_INJECTED)){
        int b=-1,down=0,up=0;
        switch(wp){
        case WM_LBUTTONDOWN:b=0;down=1;break; case WM_LBUTTONUP:b=0;up=1;break;
        case WM_RBUTTONDOWN:b=1;down=1;break; case WM_RBUTTONUP:b=1;up=1;break;
        case WM_MBUTTONDOWN:b=2;down=1;break; case WM_MBUTTONUP:b=2;up=1;break;
        case WM_XBUTTONDOWN:b=HIWORD(m->mouseData)==XBUTTON1?3:4;down=1;break;
        case WM_XBUTTONUP:b=HIWORD(m->mouseData)==XBUTTON1?3:4;up=1;break;
        case WM_MOUSEWHEEL:b=(short)HIWORD(m->mouseData)>0?5:6;down=up=1;break;
        }
        if(b>=0&&map[b]!=b){act(map[b],down,up);return 1;}
    }
    return CallNextHookEx(NULL,n,wp,lp);
}
#define BG RGB(9,6,20)
#define PANEL RGB(24,17,46)
#define ACC RGB(0,240,255)
#define HOT RGB(255,40,170)
#define TXT RGB(232,238,245)
#define DIM RGB(120,132,150)
static void box(HDC d,int x,int y,int w,int h,COLORREF c){
    RECT r={x,y,x+w,y+h}; HBRUSH b=CreateSolidBrush(c); FillRect(d,&r,b); DeleteObject(b);
}
static void txt(HDC d,int x,int y,int size,COLORREF c,const char *s){
    HFONT f=CreateFontA(size,0,0,0,size>17?FW_BOLD:FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,"Segoe UI");
    HGDIOBJ o=SelectObject(d,f); SetBkMode(d,TRANSPARENT); SetTextColor(d,c);
    TextOutA(d,x,y,s,(int)strlen(s)); SelectObject(d,o); DeleteObject(f);
}
static void card(HDC d,int x,int y,int w,int h,const char *t){
    box(d,x-1,y-1,w+2,h+2,RGB(90,40,150)); box(d,x,y,w,h,PANEL); box(d,x,y,4,h,HOT); box(d,x+w-40,y,40,3,ACC); txt(d,x+16,y+10,16,DIM,t);
}
static void paint(HWND w){
    PAINTSTRUCT ps; HDC out=BeginPaint(w,&ps); RECT rc; GetClientRect(w,&rc);
    HDC d=CreateCompatibleDC(out); HBITMAP bm=CreateCompatibleBitmap(out,rc.right,rc.bottom);
    HGDIOBJ ob=SelectObject(d,bm); box(d,0,0,rc.right,rc.bottom,BG);
    static const int steps[8]={800,1200,1600,2400,3200,4000,5000,6400};
    char s[200]; int near_=-1, speed=0, mp[3]={0};
    SystemParametersInfoA(SPI_GETMOUSESPEED,0,&speed,0);
    SystemParametersInfoA(SPI_GETMOUSE,0,mp,0);
    txt(d,20,12,30,TXT,"POPGO"); txt(d,125,12,30,ACC,"CONTROL");
    for(int i=0;i<2;i++){
        int x=500+i*140; box(d,x,14,132,32,mode==i?HOT:PANEL);
        txt(d,x+20,20,18,mode==i?BG:DIM,i?"BLUETOOTH":"2.4 GHz");
    }
    card(d,20,62,740,130,"DPI FEEL  (run F8 test once, then click a number)");
    if(mode!=NONE&&dpi[mode]>0){
        near_=0; for(int i=1;i<8;i++) if(abs(steps[i]-(int)dpi[mode])<abs(steps[near_]-(int)dpi[mode])) near_=i;
        snprintf(s,sizeof s,"about %.0f",dpi[mode]); txt(d,620,72,24,ACC,s);
    }
    for(int i=0;i<8;i++){
        int x=36+i*89; int on=mode!=NONE&&sel[mode]==i; box(d,x,108,82,48,on?HOT:BG); if(i==near_) box(d,x,152,82,4,ACC);
        sprintf(s,"%d",steps[i]); txt(d,x+20,121,19,on?BG:TXT,s);
    }
    txt(d,36,166,16,DIM,note);
    card(d,20,204,365,150,"CURSOR SPEED  (click a bar, per mode)");
    for(int i=0;i<20;i++) box(d,36+i*17,300-(i+1)*3,13,(i+1)*3,i<speed?ACC:BG);
    snprintf(s,sizeof s,"%d / 20     2.4 GHz: %d     Bluetooth: %d",speed,want[0],want[1]); txt(d,36,318,17,TXT,s);
    card(d,395,204,365,150,"REPORT RATE  (move the mouse)");
    snprintf(s,sizeof s,"%d Hz",hz); txt(d,411,232,30,TXT,s);
    int top=125; for(int i=0;i<60;i++) if(hist[i]>top) top=hist[i];
    for(int i=0;i<60;i++){int h=hist[i]*70/top; box(d,411+i*5,340-h,4,h,ACC);}
    snprintf(s,sizeof s,"Peak   2.4 GHz: %d Hz     Bluetooth: %d Hz",peak[0],peak[1]); txt(d,20,366,17,TXT,s);
    snprintf(s,sizeof s,"Enhance pointer precision: %s",mp[2]?"ON":"OFF"); txt(d,520,366,17,DIM,s);
    snprintf(s,sizeof s,"Device: %s",devId); txt(d,20,392,14,DIM,s);
    card(d,20,420,740,200,"BUTTON REMAP  (click a row to change, F9 resets all)");
    for(int i=0;i<7;i++){
        int x=36+(i/4)*362, ry=452+(i%4)*40;
        box(d,x,ry,346,34,BG); txt(d,x+12,ry+7,17,DIM,SRC[i]); txt(d,x+180,ry+7,17,map[i]!=i?HOT:TXT,DST[map[i]]);
    }
    box(d,0,0,rc.right,3,HOT); box(d,0,rc.bottom-3,rc.right,3,ACC);
    BitBlt(out,0,0,rc.right,rc.bottom,d,0,0,SRCCOPY);
    SelectObject(d,ob); DeleteObject(bm); DeleteDC(d); EndPaint(w,&ps);
}

static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    switch(m){
    case WM_INPUT:{
        RAWINPUT r; UINT sz=sizeof r;
        if(GetRawInputData((HRAWINPUT)lp,RID_INPUT,&r,&sz,sizeof(RAWINPUTHEADER))!=(UINT)-1
           && r.header.dwType==RIM_TYPEMOUSE && !(r.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)
           && (r.data.mouse.lLastX||r.data.mouse.lLastY)){
            HANDLE h=r.header.hDevice;
            if(h!=lastDev){int k=classify(h); if(k!=NONE){mode=k;lastDev=h;events=0;apply();InvalidateRect(w,NULL,TRUE);}
                else {InvalidateRect(w,NULL,TRUE);break;}}
            events++;
            if(measuring){
                if(!mDev){mDev=h;mMode=mode;}
                if(h==mDev){sumX+=r.data.mouse.lLastX;sumY+=r.data.mouse.lLastY;}
            }
        }
        break;}
    case WM_TIMER:
        hz=events*2; events=0; memmove(hist,hist+1,59*sizeof(int)); hist[59]=hz;
        if(mode!=NONE&&hz>peak[mode]) peak[mode]=hz;
        InvalidateRect(w,NULL,TRUE); return 0;
    case WM_LBUTTONDOWN:{
        int x=(short)LOWORD(lp), y=(short)HIWORD(lp);
        if(mode!=NONE&&x>=36&&x<376&&y>=235&&y<=305){want[mode]=(x-36)/17+1;sel[mode]=-1;cfg(1);apply();InvalidateRect(w,NULL,FALSE);}
        static const int st[8]={800,1200,1600,2400,3200,4000,5000,6400};
        if(y>=108&&y<156&&x>=36&&x<36+8*89){
            int i=(x-36)/89;
            if(mode==NONE||dpi[mode]<=0) strcpy(note,"Run the F8 test in this mode first");
            else{
                double f=st[i]/dpi[mode]; int best=0;
                for(int k=1;k<20;k++) if((MULT[k]-f)*(MULT[k]-f)<(MULT[best]-f)*(MULT[best]-f)) best=k;
                want[mode]=best+1; sel[mode]=i; cfg(1); apply();
                snprintf(note,sizeof note,"Feels like about %.0f DPI (Windows speed %d)",dpi[mode]*MULT[best],best+1);
            }
        }
        for(int i=0;i<7;i++){
            int bx=36+(i/4)*362, ry=452+(i%4)*40;
            if(x>=bx&&x<bx+346&&y>=ry&&y<ry+34){map[i]=(map[i]+1)%12;cfg(1);}
        }
        InvalidateRect(w,NULL,FALSE);
        return 0;}
    case WM_ERASEBKGND: return 1;
    case WM_HOTKEY:
        if(wp==2){for(int i=0;i<7;i++)map[i]=i;cfg(1);} else toggle(); InvalidateRect(w,NULL,TRUE); return 0;
    case WM_PAINT: paint(w); return 0;
    case WM_DESTROY: SystemParametersInfoA(SPI_SETMOUSESPEED,0,(PVOID)(INT_PTR)orig,0); PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(w,m,wp,lp);
}

int WINAPI WinMain(HINSTANCE hi,HINSTANCE p,LPSTR c,int show){
    WNDCLASSA wc={0}; wc.lpfnWndProc=proc; wc.hInstance=hi; wc.lpszClassName="popgo";
    wc.hCursor=LoadCursor(NULL,IDC_ARROW); wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
    RegisterClassA(&wc);
    RECT wr={0,0,780,640}; DWORD st=WS_OVERLAPPEDWINDOW&~(WS_THICKFRAME|WS_MAXIMIZEBOX);
    AdjustWindowRectEx(&wr,st,FALSE,WS_EX_TOPMOST);
    HWND w=CreateWindowExA(WS_EX_TOPMOST,"popgo","PopGo Control",st,
        CW_USEDEFAULT,CW_USEDEFAULT,wr.right-wr.left,wr.bottom-wr.top,NULL,NULL,hi,NULL);
    SystemParametersInfoA(SPI_GETMOUSESPEED,0,&orig,0); cfg(0);
    { BOOL dark=TRUE; DwmSetWindowAttribute(w,20,&dark,sizeof dark); }
    RAWINPUTDEVICE d={1,2,RIDEV_INPUTSINK,w};
    RegisterRawInputDevices(&d,1,sizeof d);
    if(!RegisterHotKey(w,1,0,VK_F8)) strcpy(note,"F8 is taken by another app; close it and reopen");
    if(!RegisterHotKey(w,2,0,VK_F9)) strcpy(note,"F9 is taken; button remap is off");
    else if(!SetWindowsHookExA(WH_MOUSE_LL,hook,hi,0)) strcpy(note,"Button remap could not start");
    SetTimer(w,1,500,NULL); ShowWindow(w,show);
    MSG m; while(GetMessageA(&m,NULL,0,0)>0){TranslateMessage(&m);DispatchMessageA(&m);}
    return 0;
}
