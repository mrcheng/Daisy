#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include "kicki_screen.h"
#include "audio.h"
#include "memory.h"
#include "settings_menu.h"

using namespace Gdiplus;
namespace
{
constexpr int width = 512, height = 964;
Memory memory;
kicki_file::Drum pending;
SoundMemory audition;
bool Previewing() { return !pending.json.empty(); }
SoundMemory& Current() { return Previewing() ? audition : memory.slots[memory.active]; }
const Settings& Sound() { return Previewing() ? pending.sound : memory.drums[memory.active].sound; }
Panel panel;
bool repeat, trigger, dirty, failed;
int drag = -1, startY, held = -1;
DWORD holdStart, lastEdit;
ULONGLONG savedUntil;
constexpr DWORD holdMs = 1500;
float startValue, cv[2]{};
Playback audio;
auto& session = audio.sync;
SettingsMenu settingsMenu;

struct BackBuffer
{
    HDC dc{};
    HBITMAP bmp{};
    HGDIOBJ prev{};
    BYTE* bits{};
    int w = 0, h = 0;

    void Release()
    {
        if(dc && prev) SelectObject(dc, prev);
        if(bmp) DeleteObject(bmp);
        if(dc) DeleteDC(dc);
        dc = nullptr; bmp = nullptr; prev = nullptr; bits = nullptr;
        w = h = 0;
    }

    bool Ensure(HDC ref, int cw, int ch)
    {
        if(cw <= 0 || ch <= 0) return false;
        if(dc && w == cw && h == ch) return true;
        Release();
        dc = CreateCompatibleDC(ref);
        if(!dc) return false;
        BITMAPINFO bi{};
        bi.bmiHeader = {sizeof(BITMAPINFOHEADER), cw, -ch, 1, 32, BI_RGB};
        bmp = CreateDIBSection(ref, &bi, DIB_RGB_COLORS, reinterpret_cast<void**>(&bits), nullptr, 0);
        if(!bmp || !bits) { Release(); return false; }
        prev = SelectObject(dc, bmp);
        if(!prev || prev == HGDI_ERROR) { prev = nullptr; Release(); return false; }
        w = cw; h = ch;
        return true;
    }

    ~BackBuffer() { Release(); }
} backBuffer;

bool ClockRunning()
{
    return session.Enabled() && session.Follow() ? session.Running() : repeat;
}

void ToggleLoop()
{
    if(session.Enabled() && session.Follow())
    {
        repeat = !session.Running();
        session.SetFollow(false);
    }
    else repeat = !repeat;
}

void Save()
{
    if(!dirty) return;
    failed = !memory.Save();
    savedUntil = failed ? 0 : GetTickCount64() + 550;
    dirty = failed;
    lastEdit = GetTickCount();
}

void Edit()
{
    if(Previewing()) return;
    dirty = true;
    lastEdit = GetTickCount();
}

void Submit()
{
    const auto& s = Current();
    panel.slot = memory.active;
    panel.dist = s.dist;
    panel.twist = s.twist;
    panel.pitch = fminf(1, fmaxf(-1, s.pitch + cv[0]));
    panel.decay = fminf(1, fmaxf(-1, s.decay + cv[1]));
    auto sound = Sound();
    if(s.twist>0 && sound.masterTwister!=s.twist) sound.twisterOn=true;
    audio.Submit(panel,sound,s.bpm,repeat,trigger);
    trigger=false;
}

void Select(HWND hwnd,unsigned i)
{
    if(Previewing())
    {
        wchar_t name[16], prompt[120];
        MultiByteToWideChar(CP_UTF8,0,bank[i].name,-1,name,16);
        swprintf_s(prompt,L"Ersätta ljudet på plats %u (%s) med det importerade ljudet?",i+1,name);
        if(MessageBoxW(hwnd,prompt,L"Kicki · Spara ljud",
                       MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES) return;
        memory.Import(i,pending);
        memory.slots[i]=audition;
        pending={};
    }
    memory.active = i;
    Edit();
    Save();
    trigger = !session.Enabled() || !ClockRunning();
}

void LoadSound(HWND hwnd,const wchar_t* path)
{
    try
    {
        auto drum=kicki_file::Load(path);
        Save();
        pending=std::move(drum);
        audition=SoundMemory::From(pending.sound);
        if(!session.Enabled()) repeat=false;
        trigger=!session.Enabled() || !ClockRunning();
        Submit();
    }
    catch(const winrt::hresult_error&)
    {
        MessageBoxW(hwnd,L"Välj ett enskilt ljud från webbsimulatorns Export slot. "
                         L"Filen måste vara en giltig .kicki-fil med alla ljudvärden.",
                    L"Kicki · Kunde inte läsa ljudet",MB_ICONWARNING);
    }
}

void CancelPanelInteraction(HWND hwnd)
{
    if(drag >= 0 || held >= 0)
    {
        drag = held = -1;
        if(GetCapture() == hwnd) ReleaseCapture();
    }
}

void OpenSound(HWND hwnd)
{
    CancelPanelInteraction(hwnd);
    settingsMenu.Close(hwnd);
    if(Previewing())
    {
        pending={};
        if(!session.Enabled()) repeat=false;
        Submit();
        return;
    }
    wchar_t file[32768]{};
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner=hwnd;
    dialog.lpstrFilter=L"Kicki-ljud (*.kicki)\0*.kicki\0";
    dialog.lpstrFile=file;
    dialog.nMaxFile=32768;
    dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
    if(GetOpenFileNameW(&dialog)) LoadSound(hwnd,file);
}

float& Control(int n)
{
    auto& s = Current();
    if(n == 0) return s.pitch;
    if(n == 1) return s.decay;
    if(n == 2) return s.dist;
    if(n == 3) return s.twist;
    return cv[n - 4];
}

void Tempo(int step)
{
    if(session.Enabled()) return;
    int& bpm = Current().bpm;
    bpm += step;
    if(bpm < 30) bpm = 30;
    if(bpm > 300) bpm = 300;
    Edit();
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

constexpr int jackY = 758;
int JackX(int i) { return 73 + 122*i; }
int DialX(int i) { return i%2 ? 372 : 140; }
int DialY(int i) { return i<2 ? 384 : 536; }

void Jack(Graphics& g,int i, bool lit)
{
    const int x=JackX(i), y=jackY;
    const bool patched = (i==1 || i==2) && cv[i-1]!=0;
    ARGB color = i==1 ? mint : orange;
    SolidBrush shadow(black), chrome(0xffc7c7be), dark(0xff31373b), accent(color);
    g.FillEllipse(&shadow,x-29,y-26,58,58);
    PointF nut[6];
    for(int k=0;k<6;k++)
        nut[k]=PointF(x+28*cosf(k*1.047198f),y+28*sinf(k*1.047198f));
    LinearGradientBrush metal(Point(x-15,y-21),Point(x+14,y+23),
                              Color(0xfffaf5e8),Color(0xff797f83));
    g.FillPolygon(&metal,nut,6);
    g.FillEllipse(&dark,x-21,y-21,42,42);
    g.FillEllipse(&chrome,x-17,y-17,34,34);
    g.FillEllipse(&shadow,x-13,y-13,26,26);
    if(patched)
    {
        g.FillEllipse(&accent,x-14,y-14,28,28);
        g.FillEllipse(&dark,x-8,y-8,16,16);
        g.FillEllipse(&accent,x-5,y-5,10,10);
    }
    if(lit && (i==0 || i==3))
    {
        Pen ring(color,3);
        g.DrawEllipse(&ring,x-30,y-30,60,60);
    }
}

void DrawMemoryStatus(Screen& oled)
{
    if(Previewing())
    {
        for(int x=0; x<66; ++x) oled.pixels[0][x]=0;
        oled.Text(1,0,"PREVIEW");
    }
    // Reserve the top-right corner beside the level meter.
    for(int x=121; x<128; ++x) oled.pixels[0][x]=0;
    if(failed)
        oled.Text(122,0,"!");
    else if(GetTickCount64() < savedUntil)
    {
        for(int x=-2; x<=2; ++x)
            for(int y=-2; y<=2; ++y)
                if(x*x+y*y<=5) oled.Dot(125+x,3+y);
    }

    if(held<0 || Previewing()) return;
    const DWORD elapsed = GetTickCount()-holdStart;
    if(elapsed<150) return; // Avoid flicker on short preset taps.
    // The held button can belong to a different preset than the playing one.
    for(int x=0; x<128; ++x)
    {
        oled.pixels[7][x]=0;
        oled.pixels[6][x]&=0x1f;
    }
    oled.Text(1,54,"RESET");
    oled.Text(42,54,bank[held].name);
    const int filled = int(128 * std::min(elapsed,holdMs) / holdMs);
    for(int x=0; x<filled; ++x) oled.Dot(x,63);
}

void Paint(Graphics& g)
{
    g.Clear(Color(ink));
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    g.SetSmoothingMode(SmoothingModeHighQuality);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    Box(g,0,0,width,79,cream);
    Label(g,L"Kicki Danielsson",164,29,33,ink);
    Label(g,L"DEN SYSTEMHOTANDE BASTRUMMAN",166,59,12,ink);
    Box(g,323,20,111,39,ink,6);
    Label(g,Previewing() ? L"AVBRYT" : L"ÖPPNA .kicki",378,39,14,cream);
    settingsMenu.DrawButton(g,session.Enabled());
    Box(g,0,79,width,5,orange);
    Box(g,50,100,412,220,black,10);
    Screen oled;
    DWORD flash;
    oled.Draw(panel,audio.Display(flash));
    DrawMemoryStatus(oled);
    static DWORD oledPixels[128 * 64];
    for(int y=0;y<64;y++)
        for(int x=0;x<128;x++)
            oledPixels[y*128+x] = (oled.pixels[y/8][x] & (1<<(y%8))) ? mint : black;
    Bitmap oledBmp(128,64,128*4,PixelFormat32bppRGB,reinterpret_cast<BYTE*>(oledPixels));
    const auto prevInterp = g.GetInterpolationMode();
    const auto prevOffset = g.GetPixelOffsetMode();
    g.SetInterpolationMode(InterpolationModeNearestNeighbor);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.DrawImage(&oledBmp,RectF(64.f,114.f,384.f,192.f));
    g.SetInterpolationMode(prevInterp);
    g.SetPixelOffsetMode(prevOffset);
    const bool lit = GetTickCount()-flash < 100;
    const wchar_t* names[] = {L"PITCH",L"DECAY",L"MASTERDIST",L"TWISTER"};
    const auto& sound = Sound();
    for(int i=0;i<4;i++)
    {
        const int x=DialX(i), y=DialY(i);
        Dial(g,x,y,Control(i)+(i<2 ? 1 : 0));
        Label(g,names[i],x,y+52,14);
        wchar_t value[32];
        if(i==0) swprintf_s(value,L"%.1f Hz",sound.baseFreq*exp2f(panel.pitch));
        else if(i==1) swprintf_s(value,L"%.0f ms",1000*sound.ampDecay*exp2f(2*panel.decay));
        else swprintf_s(value,L"%.2f×",Control(i));
        Label(g,value,x,y+72,15,i<2 && cv[i]!=0 ? (i==0 ? mint : orange) : grey);
    }
    Box(g,249,450,14,14,lit ? orange : 0xff642e24,7);
    Box(g,24,624,464,1,0xff444b50);
    Label(g,Previewing() ? L"VÄLJ PLATS FÖR ATT SPARA" : L"MEMORY",
          256,642,13,Previewing() ? mint : grey);
    for(int i=0;i<6;++i)
    {
        int x = 25+i*78;
        bool selected = !Previewing() && i==int(panel.slot);
        Box(g,x,658,71,44,selected ? orange : 0xff343b40,6);
        if(!memory.drums[i].json.empty()) Box(g,x+32,695,7,3,selected ? black : mint);
        wchar_t name[16];
        MultiByteToWideChar(CP_UTF8,0,bank[i].name,-1,name,16);
        Label(g,name,x+36,679,15,selected ? black : cream);
    }
    const wchar_t* ports[]={L"TRIG",L"PITCH CV",L"DECAY CV",L"OUT"};
    for(int i=0;i<4;++i)
    {
        int x=JackX(i);
        Jack(g,i,lit);
        Label(g,ports[i],x,805,14,i==1 ? mint : i==2 ? orange : cream);
        if(i==1 || i==2)
        {
            wchar_t volts[20];
            swprintf_s(volts,L"%+.2f V",cv[i-1]*5);
            Label(g,volts,x,825,14,grey);
        }
    }
    Box(g,24,844,135,52,orange,7);
    Label(g,L"TRIG",91,870,18,black);
    const bool playing = ClockRunning();
    Box(g,169,844,128,52,playing ? mint : 0xff343b40,7);
    Label(g,playing ? L"STOPP" : L"LOOP",233,870,16,playing ? ink : cream);
    Box(g,307,844,181,52,black,7);
    wchar_t tempo[24];
    if(session.Enabled())
    {
        swprintf_s(tempo,L"LINK   %.2f BPM",session.Tempo());
        Label(g,tempo,397,870,16,session.Peers() ? mint : grey);
    }
    else
    {
        swprintf_s(tempo,L"%d BPM",Current().bpm);
        Label(g,L"−",327,870,21,orange);
        Label(g,tempo,397,870,16);
        Label(g,L"+",468,870,21,orange);
    }
    wchar_t status[128];
    audio.Status(status);
    Label(g,status,256,919,14,grey,false);
    Label(g,L"Mellanslag   Slå     ·     1–6   Ljud     ·     R   Loop     ·     ±   Tempo",256,942,14,grey,false);
    settingsMenu.DrawMenu(g,audio);
}

int HitControl(int x, int y)
{
    for(int i=0;i<4;++i)
        if(abs(x-DialX(i))<58 && abs(y-DialY(i))<55) return i;
    for(int i=1;i<=2;++i)
        if(abs(x-JackX(i))<48 && y>=720 && y<836) return 3+i;
    return -1;
}

int PresetAt(int x,int y)
{
    if(y<658 || y>=702 || x<25 || x>=487 || (x-25)%78>=71) return -1;
    return (x-25)/78;
}

LRESULT CALLBACK Window(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    RECT rect;
    GetClientRect(hwnd,&rect);
    const int x = MulDiv(GET_X_LPARAM(l),width,rect.right ? rect.right : 1);
    const int y = MulDiv(GET_Y_LPARAM(l),height,rect.bottom ? rect.bottom : 1);
    switch(msg)
    {
        case WM_DROPFILES:
        {
            auto drop=reinterpret_cast<HDROP>(w);
            wchar_t path[32768]{};
            if(DragQueryFileW(drop,0xffffffff,nullptr,0)==1)
                DragQueryFileW(drop,0,path,32768);
            DragFinish(drop);
            if(*path) LoadSound(hwnd,path);
            else MessageBoxW(hwnd,L"Släpp en fil i taget.",L"Kicki",MB_ICONINFORMATION);
            return 0;
        }
        case WM_TIMER:
            if(!Previewing() && held>=0 && GetTickCount()-holdStart>=holdMs)
            {
                memory.Reset(held);
                held = -1;
                ReleaseCapture();
                Edit();
                Save();
                Submit();
            }
            if(dirty && GetTickCount()-lastEdit >= (failed ? 3000u : 300u)) Save();
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_SIZE:
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        case WM_GETMINMAXINFO:
        {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(l);
            const UINT dpi = GetDpiForWindow(hwnd);
            RECT r{0,0,320,MulDiv(320,height,width)};
            AdjustWindowRectExForDpi(&r,GetWindowLongW(hwnd,GWL_STYLE),FALSE,
                                     GetWindowLongW(hwnd,GWL_EXSTYLE),dpi ? dpi : GetDpiForSystem());
            mmi->ptMinTrackSize.x = r.right-r.left;
            mmi->ptMinTrackSize.y = r.bottom-r.top;
            return 0;
        }
        case WM_SIZING:
        {
            auto* rc = reinterpret_cast<RECT*>(l);
            RECT wr{}, cr{};
            GetWindowRect(hwnd,&wr);
            GetClientRect(hwnd,&cr);
            const int ncW = (wr.right-wr.left)-(cr.right-cr.left);
            const int ncH = (wr.bottom-wr.top)-(cr.bottom-cr.top);
            const int minCw = 320, minCh = MulDiv(minCw,height,width);
            int cw = std::max(minCw,int(rc->right-rc->left)-ncW);
            int ch = std::max(minCh,int(rc->bottom-rc->top)-ncH);
            if(w==WMSZ_TOP || w==WMSZ_BOTTOM)
            {
                cw = MulDiv(ch,width,height);
                rc->right = rc->left+cw+ncW;
            }
            else if(w==WMSZ_LEFT || w==WMSZ_RIGHT)
            {
                ch = MulDiv(cw,height,width);
                rc->bottom = rc->top+ch+ncH;
            }
            else
            {
                // Project corner drags onto the fixed aspect line so both
                // horizontal and vertical corner movement resize smoothly.
                const double aspect = double(width)/double(height);
                ch = std::max(minCh,int(std::lround((aspect*cw+ch)/(aspect*aspect+1.0))));
                cw = MulDiv(ch,width,height);
                if(w==WMSZ_TOPLEFT || w==WMSZ_BOTTOMLEFT) rc->left = rc->right-cw-ncW;
                else rc->right = rc->left+cw+ncW;
                if(w==WMSZ_TOPLEFT || w==WMSZ_TOPRIGHT) rc->top = rc->bottom-ch-ncH;
                else rc->bottom = rc->top+ch+ncH;
            }
            return TRUE;
        }
        case WM_DPICHANGED:
        {
            const auto* suggested = reinterpret_cast<const RECT*>(l);
            const UINT dpi = HIWORD(w);
            RECT r{};
            AdjustWindowRectExForDpi(&r,GetWindowLongW(hwnd,GWL_STYLE),FALSE,
                                     GetWindowLongW(hwnd,GWL_EXSTYLE),dpi);
            const int ncW = r.right-r.left, ncH = r.bottom-r.top;
            const int minCh = MulDiv(320,height,width);
            int ch = std::max(minCh,int(suggested->bottom-suggested->top)-ncH);
            MONITORINFO mi{sizeof(mi)};
            if(GetMonitorInfoW(MonitorFromRect(suggested,MONITOR_DEFAULTTONEAREST),&mi))
            {
                const int availH = (mi.rcWork.bottom-mi.rcWork.top)-ncH;
                const int availW = (mi.rcWork.right-mi.rcWork.left)-ncW;
                const int maxCh = std::min(availH,MulDiv(availW,height,width));
                if(maxCh > 0) ch = std::min(ch,maxCh);
            }
            const int cw = MulDiv(ch,width,height);
            SetWindowPos(hwnd,nullptr,suggested->left,suggested->top,cw+ncW,ch+ncH,
                         SWP_NOZORDER|SWP_NOACTIVATE);
            return 0;
        }
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd,&ps);
            if(backBuffer.Ensure(dc,rect.right,rect.bottom))
            {
                Bitmap bitmap(backBuffer.w,backBuffer.h,backBuffer.w*4,PixelFormat32bppRGB,
                              backBuffer.bits);
                {
                    Graphics g(&bitmap);
                    g.ScaleTransform(float(backBuffer.w)/float(width),
                                     float(backBuffer.h)/float(height));
                    Paint(g);
                }
                BitBlt(dc,0,0,backBuffer.w,backBuffer.h,backBuffer.dc,0,0,SRCCOPY);
            }
            EndPaint(hwnd,&ps);
            return 0;
        }
        case WM_KEYDOWN:
            if(w==VK_OEM_PLUS || w==VK_ADD) Tempo(1);
            if(w==VK_OEM_MINUS || w==VK_SUBTRACT) Tempo(-1);
            if(l & (1u<<30)) { Submit(); return 0; }
            if(w==VK_ESCAPE && settingsMenu.IsOpen())
            {
                settingsMenu.Close(hwnd);
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            if((w==VK_ESCAPE && Previewing()) || (w=='O' && (GetKeyState(VK_CONTROL)&0x8000)))
            {
                OpenSound(hwnd);
                return 0;
            }
            if(w>='1' && w<='6') { CancelPanelInteraction(hwnd); Select(hwnd,unsigned(w-'1')); }
            if(w==VK_SPACE) trigger=true;
            if(w=='R') ToggleLoop();
            if(w==VK_F2) audio.ToggleBuffer();
            if(w==VK_F3) audio.ToggleGain();
            if(w=='L')
            {
                CancelPanelInteraction(hwnd);
                settingsMenu.Toggle(hwnd);
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            Submit();
            return 0;
        case WM_LBUTTONDOWN:
            CancelPanelInteraction(hwnd);
            if(settingsMenu.OnMouseDown(hwnd,x,y,audio,Current().bpm,[](bool clearRepeat){
                if(clearRepeat) repeat=false;
                Submit();
            }))
            {
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            if(x>=323 && x<=434 && y>=20 && y<=59) { OpenSound(hwnd); return 0; }
            held = PresetAt(x,y);
            if(held>=0)
            {
                holdStart=GetTickCount();
                SetCapture(hwnd);
                return 0;
            }
            if(abs(x-JackX(0))<34 && abs(y-jackY)<34) trigger=true;
            if(y>=844 && y<=896)
            {
                if(x>=24 && x<159) trigger=true;
                if(x>=169 && x<297) ToggleLoop();
                if(x>=307 && x<354) Tempo(-1);
                if(x>=441 && x<=488) Tempo(1);
            }
            drag=HitControl(x,y);
            if(drag<0) { Submit(); return 0; }
            startValue=Control(drag);
            startY=y;
            SetCapture(hwnd);
            return 0;
        case WM_MOUSEMOVE:
            if(!(w & MK_LBUTTON)) return 0;
            if(settingsMenu.OnMouseMove(x,audio))
            {
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            if(held>=0 && PresetAt(x,y)!=held) ReleaseCapture();
            if(drag>=0)
            {
                float v = startValue+(startY-y)/90.f;
                const float offset = drag==2 || drag==3 ? 1.f : 0.f;
                Control(drag)=roundf(100*fminf(offset+1,fmaxf(offset-1,v)))/100;
                if(drag<4) Edit();
                Submit();
            }
            return 0;
        case WM_RBUTTONDOWN:
        {
            if(settingsMenu.OnRightDown(hwnd,x,y,audio))
            {
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            const int n=HitControl(x,y);
            if(n<0) return 0;
            Control(n)=n==2 ? Sound().masterDist : n==3 ? Sound().masterTwister : 0;
            if(n<4) Edit();
            Save();
            Submit();
            return 0;
        }
        case WM_MOUSEWHEEL:
        {
            POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};
            ScreenToClient(hwnd,&pt);
            const int wx = MulDiv(pt.x,width,rect.right ? rect.right : 1);
            const int wy = MulDiv(pt.y,height,rect.bottom ? rect.bottom : 1);
            if(settingsMenu.OnWheel(wx,wy,GET_WHEEL_DELTA_WPARAM(w),audio))
            {
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            return 0;
        }
        case WM_CAPTURECHANGED: drag=held=-1; settingsMenu.CancelDrag(); return 0;
        case WM_LBUTTONUP:
            if(settingsMenu.OnMouseUp(hwnd))
            {
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            if(held>=0 && PresetAt(x,y)==held)
            {
                const int slot=held;
                held=-1;
                ReleaseCapture();
                Select(hwnd,slot);
                Submit();
            }
            ReleaseCapture();
            Save();
            return 0;
        case WM_ENDSESSION:
            if(w) Save();
            return 0;
        case WM_DESTROY:
            Save();
            backBuffer.Release();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd,msg,w,l);
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show)
{
    if(!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
        SetProcessDPIAware();
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    memory.Load();
    ULONG_PTR token;
    GdiplusStartupInput input;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok) return 1;
    WNDCLASSW wc{};
    wc.hInstance=instance;
    wc.lpfnWndProc=Window;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.lpszClassName=L"KickiSimulator";
    if(!RegisterClassW(&wc)) return 1;
    const DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_THICKFRAME;
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    const UINT dpi = GetDpiForSystem();
    RECT frame{};
    AdjustWindowRectExForDpi(&frame,style,FALSE,0,dpi);
    const int ncW = frame.right-frame.left, ncH = frame.bottom-frame.top;
    const float maxFitW = float(std::max(1,int(work.right-work.left)-ncW-20))/float(width);
    const float maxFitH = float(std::max(1,int(work.bottom-work.top)-ncH-20))/float(height);
    const float maxFit = fminf(maxFitW,maxFitH);
    const float minScale = 320.f/float(width);
    const float target = fminf((dpi/96.f)*1.15f,2.5f);
    const float scale = fminf(maxFit,fmaxf(minScale,fminf(maxFit,target)));
    const int cw = std::max(1,int(std::lround(width*scale)));
    const int ch = MulDiv(cw,height,width);
    RECT r{0,0,cw,ch};
    AdjustWindowRectExForDpi(&r,style,FALSE,0,dpi);
    HWND hwnd=CreateWindowW(wc.lpszClassName,L"Kicki Danielsson  /  Patch SM",style,
        CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,nullptr);
    if(!hwnd || !audio.Open())
    {
        MessageBoxW(nullptr,L"Kunde inte öppna ljudutgången i Windows.",L"Kicki",MB_ICONERROR);
        return 1;
    }
    DragAcceptFiles(hwnd,TRUE);
    Submit();
    SetTimer(hwnd,1,33,nullptr);
    ShowWindow(hwnd,show);
    MSG msg;
    while(GetMessage(&msg,nullptr,0,0)>0) DispatchMessage(&msg);
    GdiplusShutdown(token);
    return 0;
}
