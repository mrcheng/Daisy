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
        TriggerKick(p.sound);
        for(int i = 0; i < 48000; i += 4)
        {
            float l[4], r[4];
            RenderKick(l, r, 4, p.sound.masterDist, p.sound.masterTwister);
            for(int j = 0; j < 4; ++j)
                if(!std::isfinite(l[j]) || l[j] != r[j]) return 1;
            fwrite(l, sizeof(float), 4, stdout);
        }
    }
}
