// Offline PCM capture over the on-board USB CDC port. No codec or external RAM.
#include "daisy.h"
#include "kicki_render.h"

namespace
{
using namespace daisy;
UsbHandle usb;
volatile uint8_t requested;
constexpr size_t kRate = 48000;
constexpr size_t kBeat = kRate / 2;
constexpr size_t kChunk = 500;
static_assert(kBeat % kChunk == 0 && kChunk % 4 == 0, "Whole blocks required");

// Keep the previous buffer intact while USB is transmitting it.
struct Packet
{
    uint32_t magic;
    uint32_t index;
    int16_t pcm[kChunk];
};
Packet packets[2];

void Receive(uint8_t* data, uint32_t* length)
{
    if(*length != 1) return;
    if(data[0] == 'K') requested = 1; // original Soda command
    if(data[0] >= '1' && data[0] <= '6') requested = data[0] - '0';
}

void Capture(const Settings& preset)
{
    InitKick(kRate);
    for(size_t n = 0; n < 8 * kBeat / kChunk; ++n)
    {
        Packet& packet = packets[n % 2];
        packet.magic = 0x494b494b; // KIKI, little endian
        packet.index = n;
        if((n * kChunk) % kBeat == 0)
            TriggerKick(preset);
        for(size_t i = 0; i < kChunk; i += 4)
        {
            float left[4], right[4];
            RenderKick(left, right, 4, preset.masterDist, preset.masterTwister);
            for(size_t j = 0; j < 4; ++j)
                packet.pcm[i + j] = static_cast<int16_t>(
                    fmaxf(-1.f, fminf(1.f, left[j])) * 32767.f);
        }
        const uint32_t start = System::GetNow();
        while(usb.TransmitInternal(reinterpret_cast<uint8_t*>(&packet),
                                  sizeof(packet)) != UsbHandle::Result::OK)
        {
            if(System::GetNow() - start > 1000)
                return;
        }
    }
}
}

int main()
{
    daisy::System system;
    daisy::System::Config config;
    config.Boost();
    system.Init(config);
    usb.Init(daisy::UsbHandle::FS_INTERNAL);
    usb.SetReceiveCallback(Receive, daisy::UsbHandle::FS_INTERNAL);
    while(true)
    {
        if(requested)
        {
            const auto slot = requested - 1;
            requested = 0;
            Capture(bank[slot].sound);
        }
    }
}
