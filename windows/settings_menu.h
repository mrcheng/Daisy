#pragma once
#include <windows.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "audio.h"

class SettingsMenu
{
    static constexpr Gdiplus::ARGB ink       = 0xff191e22;
    static constexpr Gdiplus::ARGB surface   = 0xff1f262c;
    static constexpr Gdiplus::ARGB controlBg = 0xff343b40;
    static constexpr Gdiplus::ARGB divider   = 0xff363e45;
    static constexpr Gdiplus::ARGB border    = 0xff4c565e;
    static constexpr Gdiplus::ARGB cream     = 0xfff5ecd8;
    static constexpr Gdiplus::ARGB orange    = 0xffff6738;
    static constexpr Gdiplus::ARGB grey      = 0xffabb2b2;
    static constexpr Gdiplus::ARGB dim       = 0xff6e767b;
    static constexpr Gdiplus::ARGB mint      = 0xffacffde;
    static constexpr Gdiplus::ARGB black     = 0xff0a1012;

    static constexpr int btnX = 440, btnY = 20, btnW = 61, btnH = 39;
    static constexpr int menuX = 186, menuY = 66, menuW = 315, menuH = 446;
    static constexpr int left = 204, right = 483;
    static constexpr int togW = 42, togH = 22, togX = right - togW;
    static constexpr int sliderX = left, sliderW = right - left, sliderY = 376;
    static constexpr int minOffset = -50, maxOffset = 50;

    bool open = false;
    bool draggingSlider = false;
    int wheelAccum = 0;
    int wheelTarget = 0;

    static void AddRoundRect(Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float r)
    {
        const float d = r * 2.f;
        path.AddArc(x, y, d, d, 180.f, 90.f);
        path.AddArc(x + w - d, y, d, d, 270.f, 90.f);
        path.AddArc(x + w - d, y + h - d, d, d, 0.f, 90.f);
        path.AddArc(x, y + h - d, d, d, 90.f, 90.f);
        path.CloseFigure();
    }

    static void FillRound(Gdiplus::Graphics& g, float x, float y, float w, float h, float r, Gdiplus::ARGB color)
    {
        Gdiplus::GraphicsPath path;
        AddRoundRect(path, x, y, w, h, r);
        Gdiplus::SolidBrush brush(color);
        g.FillPath(&brush, &path);
    }

    static void StrokeRound(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                            Gdiplus::ARGB color, float width)
    {
        Gdiplus::GraphicsPath path;
        AddRoundRect(path, x, y, w, h, r);
        Gdiplus::Pen pen(color, width);
        g.DrawPath(&pen, &path);
    }

    static void DrawText(Gdiplus::Graphics& g, const wchar_t* text, float x, float y, float w, float h,
                         float size, Gdiplus::ARGB color, Gdiplus::StringAlignment align, bool bold = false)
    {
        Gdiplus::Font font(L"Segoe UI", size, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
                           Gdiplus::UnitPixel);
        Gdiplus::SolidBrush brush(color);
        Gdiplus::StringFormat fmt;
        fmt.SetAlignment(align);
        fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        g.DrawString(text, -1, &font, Gdiplus::RectF(x, y, w, h), &fmt, &brush);
    }

    static void DrawToggle(Gdiplus::Graphics& g, int x, int y, bool on, bool enabled,
                           Gdiplus::ARGB onColor = orange)
    {
        const Gdiplus::ARGB track = !enabled ? 0xff282f35 : (on ? onColor : controlBg);
        const Gdiplus::ARGB knob = !enabled ? dim : (on ? black : cream);
        FillRound(g, float(x), float(y), float(togW), float(togH), togH * 0.5f, track);
        const float pad = 3.f;
        const float d = togH - pad * 2.f;
        const float kx = on ? (x + togW - pad - d) : (x + pad);
        Gdiplus::SolidBrush brush(knob);
        g.FillEllipse(&brush, kx, y + pad, d, d);
    }

    static void DrawSegment(Gdiplus::Graphics& g, int x, int y, int w, int h,
                            const wchar_t* text, bool active)
    {
        FillRound(g, float(x), float(y), float(w), float(h), 5.f, active ? orange : controlBg);
        DrawText(g, text, float(x), float(y), float(w), float(h), 12.f,
                 active ? black : cream, Gdiplus::StringAlignmentCenter, true);
    }

    static float OffsetToX(int ms)
    {
        return sliderX + float(ms - minOffset) * float(sliderW) / float(maxOffset - minOffset);
    }

    static int XToOffset(int x)
    {
        const double t = double(x - sliderX) / double(sliderW);
        const int ms = int(std::lround(t * double(maxOffset - minOffset))) + minOffset;
        return std::clamp(ms, minOffset, maxOffset);
    }

    static bool InRect(int x, int y, int rx, int ry, int rw, int rh)
    {
        return x >= rx && x <= rx + rw && y >= ry && y <= ry + rh;
    }

  public:
    bool IsOpen() const { return open; }
    bool IsDragging() const { return draggingSlider; }
    void CancelDrag(HWND hwnd = nullptr)
    {
        if(draggingSlider && hwnd && GetCapture() == hwnd) ReleaseCapture();
        draggingSlider = false;
    }
    void Close(HWND hwnd = nullptr)
    {
        CancelDrag(hwnd);
        open = false;
        wheelAccum = 0;
        wheelTarget = 0;
    }
    void Toggle(HWND hwnd = nullptr)
    {
        if(open) Close(hwnd);
        else { open = true; draggingSlider = false; wheelAccum = 0; wheelTarget = 0; }
    }

    void DrawButton(Gdiplus::Graphics& g, bool linkEnabled) const
    {
        const Gdiplus::ARGB bg = linkEnabled ? orange : ink;
        const Gdiplus::ARGB fg = linkEnabled ? black : cream;
        FillRound(g, float(btnX), float(btnY), float(btnW), float(btnH), 6.f, bg);
        if(open)
            StrokeRound(g, float(btnX) + 1.f, float(btnY) + 1.f, float(btnW) - 2.f, float(btnH) - 2.f,
                        5.5f, linkEnabled ? ink : orange, 2.f);

        // Vector gear icon centered at (462, 39.5).
        const float cx = 462.f, cy = 39.5f;
        Gdiplus::Pen tooth(fg, 2.8f);
        tooth.SetStartCap(Gdiplus::LineCapFlat);
        tooth.SetEndCap(Gdiplus::LineCapRound);
        for(int i = 0; i < 8; ++i)
        {
            const float a = i * 0.78539816f;
            const float ca = cosf(a), sa = sinf(a);
            g.DrawLine(&tooth, cx + ca * 5.2f, cy + sa * 5.2f, cx + ca * 9.0f, cy + sa * 9.0f);
        }
        Gdiplus::SolidBrush gearFill(fg), holeFill(bg);
        g.FillEllipse(&gearFill, cx - 6.6f, cy - 6.6f, 13.2f, 13.2f);
        g.FillEllipse(&holeFill, cx - 3.0f, cy - 3.0f, 6.0f, 6.0f);

        // Dropdown chevron centered at (486, 39.5).
        Gdiplus::Pen chev(fg, 2.f);
        chev.SetStartCap(Gdiplus::LineCapRound);
        chev.SetEndCap(Gdiplus::LineCapRound);
        chev.SetLineJoin(Gdiplus::LineJoinRound);
        const float dy = open ? -2.f : 2.f;
        Gdiplus::PointF pts[3] = {
            {482.f, cy - dy},
            {486.f, cy + dy},
            {490.f, cy - dy}
        };
        g.DrawLines(&chev, pts, 3);
    }

    void DrawMenu(Gdiplus::Graphics& g, const Playback& audio) const
    {
        if(!open) return;

        // Soft drop shadow behind card.
        FillRound(g, float(menuX - 2), float(menuY + 6), float(menuW + 4), float(menuH + 4), 12.f, 0x35000000);
        FillRound(g, float(menuX), float(menuY + 3), float(menuW), float(menuH + 2), 11.f, 0x55000000);

        // Main card surface and border.
        FillRound(g, float(menuX), float(menuY), float(menuW), float(menuH), 10.f, surface);
        StrokeRound(g, float(menuX) + 0.75f, float(menuY) + 0.75f, float(menuW) - 1.5f, float(menuH) - 1.5f,
                    10.f, border, 1.5f);

        // Top anchor triangle pointing at Settings button center (x = 470).
        Gdiplus::PointF notch[3] = {
            {463.f, float(menuY) + 1.5f},
            {470.f, float(menuY) - 6.f},
            {477.f, float(menuY) + 1.5f}
        };
        Gdiplus::SolidBrush notchBrush(surface);
        g.FillPolygon(&notchBrush, notch, 3);
        Gdiplus::Pen notchEdge(border, 1.5f);
        g.DrawLine(&notchEdge, notch[0], notch[1]);
        g.DrawLine(&notchEdge, notch[1], notch[2]);

        const auto& session = audio.sync;
        const bool linkOn = session.Enabled();

        // --- Section 1: ABLETON LINK ---
        DrawText(g, L"ABLETON LINK", float(left), 78.f, 200.f, 16.f, 11.f, grey,
                 Gdiplus::StringAlignmentNear, true);

        // Row 1: Enable Link
        DrawText(g, L"Aktivera Ableton Link", float(left), 98.f, 225.f, 26.f, 14.f, cream,
                 Gdiplus::StringAlignmentNear, true);
        DrawToggle(g, togX, 100, linkOn, true, orange);

        // Row 2: Live Link status
        wchar_t status[96];
        if(linkOn)
            swprintf_s(status, L"Link-enheter: %zu   ·   %.2f BPM", session.Peers(), session.Tempo());
        else wcscpy_s(status, L"Avstängd");
        DrawText(g, status, float(left), 127.f, float(right - left), 18.f, 12.f,
                 linkOn && session.Peers() ? mint : grey, Gdiplus::StringAlignmentNear, false);

        // Row 3: Follow Start/Stop
        DrawText(g, L"Följ start och stopp", float(left), 152.f, 225.f, 26.f, 14.f,
                 linkOn ? cream : dim, Gdiplus::StringAlignmentNear, false);
        DrawToggle(g, togX, 154, session.Follow(), linkOn, orange);

        // Row 4: Transport status
        const wchar_t* transport =
            !linkOn ? L"Lokalt tempo från valt ljud" :
            !session.Follow() ? L"Starta själv med LOOP" :
            session.Running() ? L"Spelar i takt" : L"Väntar på start från Link";
        DrawText(g, transport, float(left), 181.f, float(right - left), 18.f, 12.f,
                 linkOn && session.Follow() && session.Running() ? mint : grey,
                 Gdiplus::StringAlignmentNear, false);

        // Row 5: Beat division (1/2, 1/4, 1/8, 1/16)
        DrawText(g, L"Slagindelning", float(left), 208.f, 108.f, 26.f, 13.f, cream,
                 Gdiplus::StringAlignmentNear, false);
        const wchar_t* divs[4] = {L"1/2", L"1/4", L"1/8", L"1/16"};
        const int curDiv = session.Division();
        for(int i = 0; i < 4; ++i)
            DrawSegment(g, 315 + i * 43, 208, 39, 26, divs[i], curDiv == i);

        // Row 6: Quantum (1-32, default 4)
        DrawText(g, L"Quantum", float(left), 242.f, 140.f, 26.f, 13.f, cream,
                 Gdiplus::StringAlignmentNear, false);
        FillRound(g, 363.f, 242.f, 120.f, 26.f, 5.f, black);
        FillRound(g, 363.f, 242.f, 30.f, 26.f, 5.f, controlBg);
        FillRound(g, 453.f, 242.f, 30.f, 26.f, 5.f, controlBg);
        DrawText(g, L"−", 363.f, 241.f, 30.f, 26.f, 16.f,
                 session.Quantum() > 1 ? orange : dim, Gdiplus::StringAlignmentCenter, true);
        wchar_t qText[16];
        swprintf_s(qText, L"%d", session.Quantum());
        DrawText(g, qText, 393.f, 242.f, 60.f, 26.f, 13.f, cream, Gdiplus::StringAlignmentCenter, true);
        DrawText(g, L"+", 453.f, 241.f, 30.f, 26.f, 16.f,
                 session.Quantum() < 32 ? orange : dim, Gdiplus::StringAlignmentCenter, true);

        // Divider 1
        Gdiplus::SolidBrush divBrush(divider);
        g.FillRectangle(&divBrush, left, 280, right - left, 1);

        // --- Section 2: LATENS ---
        DrawText(g, L"LATENS", float(left), 290.f, 200.f, 16.f, 11.f, grey,
                 Gdiplus::StringAlignmentNear, true);

        // Row 7: Auto latency toggle + live readout
        const int drvMs = audio.DriverLatencyMs();
        wchar_t autoLabel[64];
        if(drvMs >= 0) swprintf_s(autoLabel, L"Auto latens (+%d ms)", drvMs);
        else wcscpy_s(autoLabel, L"Auto latens");
        DrawText(g, autoLabel, float(left), 310.f, 230.f, 26.f, 13.f, cream,
                 Gdiplus::StringAlignmentNear, false);
        DrawToggle(g, togX, 312, audio.AutoLatency(), true, mint);

        // Row 8: Small latency override/trim slider (-50..+50 ms)
        const int offset = session.Offset();
        DrawText(g, L"Tidsjustering", float(left), 346.f, 160.f, 18.f, 13.f, cream,
                 Gdiplus::StringAlignmentNear, false);
        wchar_t offText[24];
        if(offset > 0) swprintf_s(offText, L"+%d ms", offset);
        else if(offset < 0) swprintf_s(offText, L"−%d ms", -offset);
        else wcscpy_s(offText, L"0 ms");
        DrawText(g, offText, 360.f, 346.f, float(right - 360), 18.f, 13.f,
                 offset != 0 ? orange : grey, Gdiplus::StringAlignmentFar, true);

        const float centerX = OffsetToX(0);
        const float thumbX = OffsetToX(offset);
        FillRound(g, float(sliderX), float(sliderY) - 2.5f, float(sliderW), 5.f, 2.5f, black);
        Gdiplus::Pen tickPen(border, 1.5f);
        g.DrawLine(&tickPen, centerX, float(sliderY) - 6.f, centerX, float(sliderY) + 6.f);
        if(offset != 0)
        {
            const float x0 = std::min(centerX, thumbX);
            const float x1 = std::max(centerX, thumbX);
            FillRound(g, x0, float(sliderY) - 2.5f, std::max(3.f, x1 - x0), 5.f, 2.5f, orange);
        }
        Gdiplus::SolidBrush thumbShadow(black), thumbFill(cream);
        g.FillEllipse(&thumbShadow, thumbX - 8.f, float(sliderY) - 8.f, 16.f, 16.f);
        g.FillEllipse(&thumbFill, thumbX - 6.f, float(sliderY) - 6.f, 12.f, 12.f);

        DrawText(g, L"−50", float(sliderX), 387.f, 40.f, 14.f, 10.f, dim, Gdiplus::StringAlignmentNear);
        DrawText(g, L"0", centerX - 20.f, 387.f, 40.f, 14.f, 10.f, dim, Gdiplus::StringAlignmentCenter);
        DrawText(g, L"+50 ms", float(right - 60), 387.f, 60.f, 14.f, 10.f, dim, Gdiplus::StringAlignmentFar);

        // Divider 2
        g.FillRectangle(&divBrush, left, 408, right - left, 1);

        // --- Section 3: LJUD ---
        DrawText(g, L"LJUD", float(left), 418.f, 200.f, 16.f, 11.f, grey,
                 Gdiplus::StringAlignmentNear, true);

        // Row 9: Audio queue (F2)
        DrawText(g, L"Ljudkö (F2)", float(left), 436.f, 145.f, 26.f, 13.f, cream,
                 Gdiplus::StringAlignmentNear, false);
        wchar_t normalLbl[16], extraLbl[16];
        swprintf_s(normalLbl, L"%u ms", audio.NormalMs());
        swprintf_s(extraLbl, L"%u ms", audio.ExtraMs());
        DrawSegment(g, 363, 436, 58, 26, normalLbl, !audio.ExtraBuffer());
        DrawSegment(g, 425, 436, 58, 26, extraLbl, audio.ExtraBuffer());

        // Row 10: Output level (F3)
        DrawText(g, L"Utnivå (F3)", float(left), 470.f, 145.f, 26.f, 13.f, cream,
                 Gdiplus::StringAlignmentNear, false);
        DrawSegment(g, 363, 470, 58, 26, L"0 dB", !audio.Attenuate());
        DrawSegment(g, 425, 470, 58, 26, L"−6 dB", audio.Attenuate());
    }

    template <typename OnLinkChanged>
    bool OnMouseDown(HWND hwnd, int x, int y, Playback& audio, int localBpm, OnLinkChanged onLinkChanged)
    {
        if(InRect(x, y, btnX, btnY, btnW, btnH))
        {
            Toggle(hwnd);
            return true;
        }
        if(!open) return false;
        if(!InRect(x, y, menuX, menuY, menuW, menuH))
        {
            Close(hwnd);
            return true;
        }

        auto& session = audio.sync;
        if(InRect(x, y, left, 96, right - left, 30))
        {
            session.Enable(!session.Enabled(), localBpm);
            onLinkChanged(session.Follow());
            return true;
        }
        if(session.Enabled() && InRect(x, y, left, 150, right - left, 30))
        {
            session.SetFollow(!session.Follow());
            onLinkChanged(true);
            return true;
        }
        if(y >= 206 && y <= 236)
        {
            for(int i = 0; i < 4; ++i)
                if(InRect(x, y, 315 + i * 43, 206, 39, 30))
                {
                    session.SetDivision(i);
                    return true;
                }
        }
        if(y >= 240 && y <= 270)
        {
            if(InRect(x, y, 363, 240, 30, 30))
            {
                session.SetQuantum(session.Quantum() - 1);
                return true;
            }
            if(InRect(x, y, 453, 240, 30, 30))
            {
                session.SetQuantum(session.Quantum() + 1);
                return true;
            }
        }
        if(InRect(x, y, left, 308, right - left, 30))
        {
            audio.SetAutoLatency(!audio.AutoLatency());
            return true;
        }
        if(InRect(x, y, sliderX - 8, 358, sliderW + 16, 36))
        {
            draggingSlider = true;
            session.SetOffset(XToOffset(x));
            SetCapture(hwnd);
            return true;
        }
        if(y >= 434 && y <= 464)
        {
            if(InRect(x, y, 363, 434, 58, 30)) { audio.SetExtraBuffer(false); return true; }
            if(InRect(x, y, 425, 434, 58, 30)) { audio.SetExtraBuffer(true); return true; }
        }
        if(y >= 468 && y <= 498)
        {
            if(InRect(x, y, 363, 468, 58, 30)) { audio.SetAttenuate(false); return true; }
            if(InRect(x, y, 425, 468, 58, 30)) { audio.SetAttenuate(true); return true; }
        }
        return true;
    }

    bool OnMouseMove(int x, Playback& audio)
    {
        if(!draggingSlider) return false;
        audio.sync.SetOffset(XToOffset(x));
        return true;
    }

    bool OnMouseUp(HWND hwnd = nullptr)
    {
        if(!draggingSlider) return false;
        CancelDrag(hwnd);
        return true;
    }

    bool OnRightDown(HWND hwnd, int x, int y, Playback& audio)
    {
        if(!open) return false;
        if(!InRect(x, y, menuX, menuY, menuW, menuH))
        {
            Close(hwnd);
            return true;
        }
        CancelDrag(hwnd);
        if(InRect(x, y, sliderX - 8, 344, sliderW + 16, 56))
            audio.sync.SetOffset(0);
        else if(InRect(x, y, 363, 240, 120, 30))
            audio.sync.SetQuantum(4);
        return true;
    }

    bool OnWheel(int x, int y, int delta, Playback& audio)
    {
        if(!open || !InRect(x, y, menuX, menuY, menuW, menuH)) return false;
        int target = 0;
        if(InRect(x, y, sliderX - 8, 344, sliderW + 16, 60)) target = 1;
        else if(InRect(x, y, left, 238, right - left, 34)) target = 2;
        if(!target) { wheelAccum = 0; wheelTarget = 0; return true; }
        if(target != wheelTarget) { wheelAccum = 0; wheelTarget = target; }
        wheelAccum += delta;
        const int steps = wheelAccum / WHEEL_DELTA;
        if(!steps) return true;
        wheelAccum -= steps * WHEEL_DELTA;
        if(target == 1) audio.sync.SetOffset(audio.sync.Offset() + steps);
        else if(target == 2) audio.sync.SetQuantum(audio.sync.Quantum() + steps);
        return true;
    }
};
