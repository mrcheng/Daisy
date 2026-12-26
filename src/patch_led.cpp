// USB-only check. Avoid initializing the unpowered audio codec.
#include "daisy.h"

int main()
{
    daisy::System system;
    daisy::System::Config config;
    system.Init(config);

    // PIN_USER_LED in libDaisy/src/daisy_patch_sm.cpp.
    daisy::GPIO led;
    led.Init(daisy::Pin(daisy::PORTC, 7), daisy::GPIO::Mode::OUTPUT);
    while(true)
    {
        led.Write(true);
        daisy::System::Delay(80);
        led.Write(false);
        daisy::System::Delay(420);
    }
}
