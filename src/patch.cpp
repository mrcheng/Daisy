#include "daisy_patch_sm.h"
#include "util/scopedirqblocker.h"
#include "kicki_screen.h"
#include <math.h>

using namespace daisy;
using Board = patch_sm::DaisyPatchSM;
Board hw;
Panel panel;
Switch keys[6];
I2CHandle bus;
uint8_t address;
Screen screen;

// Poll one page at a time between button scans, outside the audio interrupt.
bool Send(uint8_t* bytes, size_t count)
{
    return bus.TransmitBlocking(address, bytes, count, 8) == I2CHandle::Result::OK;
}

void InitScreen()
{
    I2CHandle::Config config;
    config.periph = I2CHandle::Config::Peripheral::I2C_1;
    config.mode = I2CHandle::Config::Mode::I2C_MASTER;
    config.speed = I2CHandle::Config::Speed::I2C_400KHZ;
    config.pin_config.scl = Board::B7;
    config.pin_config.sda = Board::B8;
    if(bus.Init(config) != I2CHandle::Result::OK) return;
    uint8_t init[] = {0, 0xae, 0xd5, 0x80, 0xa8, 63, 0xd3, 0, 0x40,
                      0x8d, 0x14, 0x20, 2, 0xa1, 0xc8, 0xda, 0x12,
                      0x81, 0x8f, 0xd9, 0xf1, 0xdb, 0x40, 0xa4, 0xa6, 0xaf};
    address = 0x3d;
    if(!Send(init, sizeof init))
    {
        address = 0x3c;
        if(!Send(init, sizeof init)) address = 0;
    }
}

void UpdateScreen()
{
    static unsigned page;
    static uint32_t last;
    if(!address) return;
    if(!page)
    {
        if(System::GetNow() - last < 40) return;
        last = System::GetNow();
        Panel display;
        Scope trace;
        {
            ScopedIrqBlocker guard;
            display = panel;
            trace = ReadScope();
        }
        screen.Draw(display, trace);
    }
    uint8_t cmd[] = {0, uint8_t(0xb0 + page), 0, 0x10};
    uint8_t bytes[129] = {0x40};
    for(unsigned x = 0; x < 128; ++x) bytes[x+1] = screen.pixels[page][x];
    if(!Send(cmd, sizeof cmd) || !Send(bytes, sizeof bytes)) address = 0;
    page = (page + 1) % 8;
}

// Recall stored values until each pot crosses its preset position.
struct Pickup
{
    bool active = false;
    float previous = -1;
    void Update(float input, float& value)
    {
        const float knob = fminf(2, fmaxf(0, 2 * input));
        if(fabsf(knob - value) < .035f
           || (previous >= 0 && (knob - value) * (previous - value) < 0))
            active = true;
        previous = knob;
        if(active) value = knob;
    }
};
Pickup dist, twist;
volatile unsigned selection; // low byte = slot, upper bits count button presses

void AudioCallback(AudioHandle::InputBuffer, AudioHandle::OutputBuffer out, size_t size)
{
    static unsigned led, warmup;
    static unsigned seen;
    hw.ProcessAnalogControls();
    const unsigned request = selection;
    if(request != seen)
    {
        seen = request;
        panel.Select(request & 0xffu);
        dist.active = twist.active = false;
    }
    if(warmup < 2400)
        warmup += size;
    else
    {
        dist.Update(hw.GetAdcValue(patch_sm::CV_3), panel.dist);
        twist.Update(hw.GetAdcValue(patch_sm::CV_4), panel.twist);
    }
#ifdef KICKI_DEMO
    static unsigned countdown;
    const bool hit = !countdown;
    if(hit) countdown = 24000;
    countdown -= size;
#else
    const bool hit = hw.gate_in_1.Trig();
    panel.pitch = hw.GetAdcValue(patch_sm::CV_1);
    panel.decay = hw.GetAdcValue(patch_sm::CV_2);
#endif
    if(hit)
    {
        TriggerKick(bank[panel.slot].sound, panel.pitch, panel.decay);
        led = 2400;
        hw.SetLed(true);
        hw.gate_out_1.Write(true);
    }
    if(led && (led -= size) == 0)
    {
        hw.SetLed(false);
        hw.gate_out_1.Write(false);
    }
    RenderKick(out[0], out[1], size, panel.dist, panel.twist);
}

int main()
{
    hw.Init();
    hw.SetAudioBlockSize(4);
    InitKick(hw.AudioSampleRate());
    const Pin pins[] = {Board::D2, Board::D3, Board::D4, Board::D5, Board::D6, Board::D7};
    for(unsigned i = 0; i < 6; ++i) keys[i].Init(pins[i]);
    InitScreen();
    hw.StartAudio(AudioCallback);
    while(true)
    {
        for(unsigned i = 0; i < 6; ++i)
        {
            keys[i].Debounce();
            if(keys[i].RisingEdge()) selection = ((selection + 256) & ~255u) | i;
        }
        UpdateScreen();
    }
}
