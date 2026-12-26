#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <gdiplus.h>
#include <cmath>
#include <cwchar>
#include "kicki_screen.h"

using namespace Gdiplus;
namespace
{
constexpr int width = 512, height = 738, frames = 480;
Panel panel;
bool repeat, trigger;
int bpm = int(bank[0].sound.bpm), drag = -1, startY;
float startValue;
DWORD flash;
HWAVEOUT audio;
WAVEHDR buffers[5];
short samples[5][frames];
unsigned countdown;

// The window receives WOM_DONE. Sound and input run on the same thread.
void Fill(WAVEHDR& buffer)
{
    auto pcm = reinterpret_cast<short*>(buffer.lpData);
    for(int i = 0; i < frames; i += 4)
    {
        if(trigger || (repeat && !countdown))
        {
            trigger = false;
            TriggerKick(bank[panel.slot].sound, panel.pitch, panel.decay);
            countdown = (720000 / bpm) * 4;
            flash = GetTickCount();
        }
        if(countdown) countdown -= 4;
        float l[4], r[4];
        RenderKick(l, r, 4, panel.dist, panel.twist);
        for(int j = 0; j < 4; ++j)
            pcm[i+j] = short(32767 * fminf(1, fmaxf(-1, l[j])));
    }
    waveOutWrite(audio, &buffer, sizeof buffer);
}

bool OpenAudio(HWND window)
{
    WAVEFORMATEX fmt{WAVE_FORMAT_PCM, 1, 48000, 96000, 2, 16, 0};
    if(waveOutOpen(&audio, WAVE_MAPPER, &fmt, DWORD_PTR(window), 0, CALLBACK_WINDOW))
        return false;
    InitKick(48000);
    for(int i = 0; i < 5; ++i)
    {
        buffers[i].lpData = reinterpret_cast<char*>(samples[i]);
        buffers[i].dwBufferLength = sizeof samples[i];
        if(waveOutPrepareHeader(audio, &buffers[i], sizeof(WAVEHDR))) return false;
        Fill(buffers[i]);
    }
    return true;
}

constexpr ARGB ink = 0xff191e22, cream = 0xfff5ecd8, orange = 0xffff6738,
               grey = 0xffabb2b2, mint = 0xffacffde, black = 0xff0a1012;
void Box(Graphics& g, int x, int y, int w, int h, ARGB color, int radius = 0)
{
    SolidBrush brush(color);
    if(!radius) {g.FillRectangle(&brush,x,y,w,h); return;}
    int d = radius * 2;
    GraphicsPath path;
    path.AddArc(x,y,d,d,180,90);
    path.AddArc(x+w-d,y,d,d,270,90);
    path.AddArc(x+w-d,y+h-d,d,d,0,90);
    path.AddArc(x,y+h-d,d,d,90,90);
    path.CloseFigure();
    g.FillPath(&brush,&path);
}

void Label(Graphics& g, const wchar_t* text, int x, int y, int size,
           ARGB color = cream, bool bold = true)
{
    Font font(L"Segoe UI",float(size),bold ? FontStyleBold : FontStyleRegular,UnitPixel);
    SolidBrush brush(color);
    StringFormat format;
    format.SetAlignment(StringAlignmentCenter);
    format.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(text,-1,&font,PointF(float(x),float(y)),&format,&brush);
}

void Dial(Graphics& g,int x,int y,float value)
{
    Pen tick(grey,1.3f), accent(orange,3.f);
    auto point = [=](float t,float radius) {
        float a = (t * 270 + 135) * .017453293f;
        return PointF(x+cosf(a)*radius,y+sinf(a)*radius);
    };
    for(int n = 0; n <= 24; ++n)
        g.DrawLine(n%6 ? &tick : &accent,point(n/24.f,44),point(n/24.f,n%6 ? 48.f : 51.f));
    SolidBrush dark(black);
    g.FillEllipse(&dark,x-41,y-38,82,84);
    LinearGradientBrush body(Point(x,y-38),Point(x,y+38),Color(0xff656b6d),Color(0xff262b30));
    g.FillEllipse(&body,x-39,y-39,78,78);
    SolidBrush cap(0xff252b30);
    g.FillEllipse(&cap,x-33,y-33,66,66);
    Pen pointer(cream,4.f);
    g.DrawLine(&pointer,point(value/2,13),point(value/2,35));
}

void Paint(Graphics& g)
{
    g.Clear(Color(ink));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    Box(g,0,0,width,79,cream);
    Label(g,L"Kicki Danielsson",164,29,33,ink);
    Label(g,L"DEN SYSTEMHOTANDE BASTRUMMAN",166,59,12,ink);
    Box(g,394,22,81,35,ink,6);
    Label(g,L"KD  /  01",435,39,14,cream);
    Box(g,0,79,width,5,orange);
    Box(g,50,100,412,220,black,10);
    Screen oled;
    oled.Draw(panel,ReadScope());
    g.SetSmoothingMode(SmoothingModeNone);
    SolidBrush dot(mint);
    for(int y=0;y<64;y++)
        for(int x=0;x<128;x++)
            if(oled.pixels[y/8][x] & (1<<(y%8)))
                g.FillRectangle(&dot,64+3*x,114+3*y,3,3);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    Dial(g,140,388,panel.dist);
    Dial(g,372,388,panel.twist);
    Label(g,L"MASTERDIST",140,450,14);
    Label(g,L"TWISTER",372,450,14);
    Box(g,249,380,14,14,GetTickCount()-flash < 100 ? orange : 0xff642e24,7);
    Box(g,24,475,464,1,0xff444b50);
    for(unsigned i=0;i<6;++i)
    {
        int x = 25+i*78;
        bool selected = i==panel.slot;
        Box(g,x,493,71,48,selected ? orange : 0xff343b40,6);
        wchar_t name[16];
        MultiByteToWideChar(CP_UTF8,0,bank[i].name,-1,name,16);
        Label(g,name,x+36,517,15,selected ? black : cream);
    }
    for(int i=0;i<2;++i)
    {
        int x = 30 + i * 238;
        float cv = i ? panel.decay : panel.pitch;
        Label(g,i ? L"CV2   DECAY" : L"CV1   PITCH",x+46,568,13,grey);
        wchar_t volts[20];
        swprintf_s(volts,L"%+.2f V",cv*5);
        Label(g,volts,x+180,568,13,cream);
        Box(g,x,590,214,4,0xff586369);
        Box(g,x+105,585,3,14,grey);
        Box(g,x+101+int(107*cv),583,12,18,orange,3);
    }
    Box(g,24,622,135,58,orange,7);
    Label(g,L"TRIG",91,651,18,black);
    Box(g,169,622,128,58,repeat ? mint : 0xff343b40,7);
    Label(g,repeat ? L"STOPP" : L"LOOP",233,651,16,repeat ? ink : cream);
    Box(g,307,622,181,58,black,7);
    wchar_t tempo[24];
    swprintf_s(tempo,L"%d BPM",bpm);
    Label(g,L"−",327,650,21,orange);
    Label(g,tempo,397,651,16);
    Label(g,L"+",468,650,21,orange);
    Label(g,L"Mellanslag   Slå     ·     1–6   Ljud     ·     R   Loop     ·     ±   Tempo",256,709,14,grey,false);
}

void Select(unsigned i)
{
    panel.Select(i);
    bpm = int(bank[i].sound.bpm);
    trigger = true;
}

void Toggle()
{
    repeat = !repeat;
    countdown = 0;
}

void Tempo(int step)
{
    bpm += step;
    if(bpm < 40) bpm = 40;
    if(bpm > 240) bpm = 240;
}

float& Control(int n)
{
    return n==0 ? panel.dist : n==1 ? panel.twist : n==2 ? panel.pitch : panel.decay;
}

LRESULT CALLBACK Window(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    RECT rect;
    GetClientRect(hwnd,&rect);
    const int x = MulDiv(GET_X_LPARAM(l),width,rect.right ? rect.right : 1);
    const int y = MulDiv(GET_Y_LPARAM(l),height,rect.bottom ? rect.bottom : 1);
    switch(msg)
    {
        case MM_WOM_DONE:
            if(audio) Fill(*reinterpret_cast<WAVEHDR*>(l));
            return 0;
        case WM_TIMER:
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd,&ps);
            Bitmap bitmap(width,height,PixelFormat32bppPARGB);
            { Graphics g(&bitmap); Paint(g); }
            {
                Graphics g(dc);
                g.SetInterpolationMode(InterpolationModeNearestNeighbor);
                g.SetPixelOffsetMode(PixelOffsetModeHalf);
                g.DrawImage(&bitmap,0,0,int(rect.right),int(rect.bottom));
            }
            EndPaint(hwnd,&ps);
            return 0;
        }
        case WM_KEYDOWN:
            if(w==VK_OEM_PLUS || w==VK_ADD) Tempo(1);
            if(w==VK_OEM_MINUS || w==VK_SUBTRACT) Tempo(-1);
            if(l & (1u<<30)) return 0;
            if(w>='1' && w<='6') Select(unsigned(w-'1'));
            if(w==VK_SPACE) trigger=true;
            if(w=='R') Toggle();
            return 0;
        case WM_LBUTTONDOWN:
            if(y>=493 && y<=541 && x>=25 && x<487) Select((x-25)/78);
            if(y>=622 && y<=680)
            {
                if(x>=24 && x<159) trigger=true;
                if(x>=169 && x<297) Toggle();
                if(x>=307 && x<354) Tempo(-1);
                if(x>=441 && x<=488) Tempo(1);
            }
            if(y>=332 && y<=447 && abs(x-(x<256 ? 140 : 372))<60)
                drag = x<256 ? 0 : 1;
            if(y>=572 && y<=610) drag = x<256 ? 2 : 3;
            if(drag<0) return 0;
            startValue=Control(drag);
            startY=y;
            SetCapture(hwnd);
            [[fallthrough]];
        case WM_MOUSEMOVE:
            if(drag>=0)
            {
                float v = drag<2 ? startValue+(startY-y)/85.f : (x-(drag==2?137:375))/107.f;
                Control(drag)=drag<2 ? fminf(2,fmaxf(0,v)) : fminf(1,fmaxf(-1,v));
            }
            return 0;
        case WM_RBUTTONDOWN:
            if(y>=550 && y<=610) Control(x<256?2:3)=0;
            return 0;
        case WM_CAPTURECHANGED: drag=-1; return 0;
        case WM_LBUTTONUP: ReleaseCapture(); return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd,msg,w,l);
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show)
{
    SetProcessDPIAware();
    ULONG_PTR token;
    GdiplusStartupInput input;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok) return 1;
    WNDCLASSW wc{};
    wc.hInstance=instance;
    wc.lpfnWndProc=Window;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.lpszClassName=L"KickiSimulator";
    if(!RegisterClassW(&wc)) return 1;
    const DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT work;
    SystemParametersInfo(SPI_GETWORKAREA,0,&work,0);
    float scale=fminf(GetSystemMetrics(SM_CYSCREEN)/1000.f,(work.bottom-work.top-60.f)/height);
    RECT r{0,0,LONG(width*scale),LONG(height*scale)};
    AdjustWindowRect(&r,style,FALSE);
    HWND hwnd=CreateWindowW(wc.lpszClassName,L"Kicki Danielsson  /  Patch SM",style,
        CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,nullptr);
    if(!hwnd || !OpenAudio(hwnd))
    {
        MessageBoxW(nullptr,L"Kunde inte öppna ljudutgången i Windows.",L"Kicki",MB_ICONERROR);
        return 1;
    }
    SetTimer(hwnd,1,33,nullptr);
    ShowWindow(hwnd,show);
    MSG msg;
    while(GetMessage(&msg,nullptr,0,0)>0) DispatchMessage(&msg);
    waveOutReset(audio);
    for(auto& buffer : buffers) waveOutUnprepareHeader(audio,&buffer,sizeof buffer);
    waveOutClose(audio);
    GdiplusShutdown(token);
    return 0;
}
