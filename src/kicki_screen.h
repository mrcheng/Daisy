#pragma once
#include "kicki_render.h"
#include "util/oled_fonts.h"

// Native SSD1306 page order, also displayed pixel-for-pixel by the Windows app.
struct Screen
{
    uint8_t pixels[8][128];

    void Dot(int x, int y)
    {
        if(unsigned(x) < 128 && unsigned(y) < 64)
            pixels[y / 8][x] |= 1u << (y % 8);
    }

    void Text(int x, int y, const char* text)
    {
        while(*text)
        {
            unsigned char code = *text++;
            if(code == 0xc3 && (unsigned char)*text == 0xa4)
            {
                ++text;
                code = 'a';
                Dot(x + 1, y);
                Dot(x + 3, y);
            }
            if(code < 32 || code > 126) code = '?';
            const auto glyph = Font_6x8.data + (code - 32) * 8;
            for(int j = 0; j < 8; ++j)
                for(int i = 0; i < 6; ++i)
                    if(glyph[j] & (0x8000 >> i)) Dot(x + i, y + j);
            x += 6;
        }
    }

    void Value(int x, int y, float value)
    {
        const int n = int(value * 100 + .5f);
        const char number[] = {char('0'+n/100), '.', char('0'+n/10%10), char('0'+n%10), 0};
        Text(x, y, number);
    }

    void Draw(const Panel& panel, const Scope& scope)
    {
        *this = {};
        const char slot[] = {'0', char('1' + panel.slot), 0};
        Text(1, 1, slot);
        Text(18, 1, bank[panel.slot].name);
        for(int i = 0; i < 20; ++i)
            for(int y = i < scope.level * 26 ? 1 : 7; y <= 7; ++y)
                for(int x = 0; x < 2; ++x) Dot(68 + i * 3 + x, y);
        int last = 30;
        for(int x = 0; x < 128; ++x)
        {
            const int y = 30 - scope.trace[x] * 18 / 127;
            for(int j = last; j != y; j += y > last ? 1 : -1) Dot(x, j);
            Dot(x, y);
            last = y;
            if(x % 3 == 0) Dot(x, 51);
        }
        Text(1, 55, "DIST");
        Value(31, 55, panel.dist);
        Text(68, 55, "TWIST");
        Value(103, 55, panel.twist);
    }
};
