#include "kicki_render.h"
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <cmath>

int main()
{
    _setmode(_fileno(stdout), _O_BINARY);
    InitKick(48000);
    for(const Preset& p : bank)
    {
        KickVoice dry{}, wet{};
        dry.Init(48000);
        wet.Init(48000);
        dry.Trigger(p.sound, 0, 0);
        wet.Trigger(p.sound, 0, 0);
        float maxDifference = 0;
        TriggerKick(p.sound);
        for(int i = 0; i < 48000; i += 4)
        {
            float l[4], r[4];
            float a[4], b[4];
            dry.Render(a, r, 4, p.sound.masterDist, 0);
            wet.Render(b, r, 4, p.sound.masterDist, 2);
            RenderKick(l, r, 4, p.sound.masterDist, p.sound.masterTwister);
            for(int j = 0; j < 4; ++j)
            {
                maxDifference = std::fmax(maxDifference, std::fabs(a[j] - b[j]));
                if(!std::isfinite(l[j]) || l[j] != r[j]) return 1;
            }
            fwrite(l, sizeof(float), 4, stdout);
        }
        fprintf(stderr, "%s Twister 0 to 2: peak difference %.5f\n", p.name, maxDifference);
        if(maxDifference < .001f) return 2;
    }
}
