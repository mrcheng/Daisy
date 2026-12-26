#include "kicki_render.h"
#include <math.h>
#include "Filters/svf.h"

static float Unit(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

uint32_t KickVoice::Samples(float sec)
{
    const auto n = static_cast<uint32_t>(sec * rate + 0.5f);
    return n ? n : 1;
}

float KickVoice::Amp()
{
    if(pos < attack)
        return float(pos) / attack;
    if(pos < decay_end)
        return 1 + (sound.sustain - 1) * (pos - attack) / (decay_end - attack);
    if(pos < release_end)
        return sound.sustain * (release_end - pos) / (release_end - decay_end);
    return 0;
}

static float Saturate(float x, float drive)
{
    x *= 1 + 20 * drive;
    return x / (1 + fabsf(x));
}

float KickVoice::Twister(float x, float master)
{
    const float pull = Unit(sound.twisterPull * master);
    if(!sound.twisterOn || pull == 0 || sound.twisterRatio <= 1)
        return x;
    const float level = fabsf(x) * (1 + 1.4f * Unit(sound.twisterAccent * master));
    const float coeff = level > env ? attack_coeff : release_coeff;
    env = coeff * env + (1 - coeff) * level;
    const float target = Unit((env - .18f) / .82f) * pull
                         * (1 - 1 / sound.twisterRatio) * .72f;
    sag += (target - sag) * (target > sag ? .18f : 1 - release_coeff);
    const float strain = Unit(sound.twisterStruggle * master) * sag;
    if(strain > 0)
        x = Saturate(x + sinf(x * 24) * strain * .025f, strain * .35f);
    return x * (1 - sag);
}

void KickVoice::Init(float sample_rate)
{
    rate = sample_rate;
    pos = end = 0;
    scope = {};
}

void KickVoice::Trigger(const Settings& s, float pitch, float decay)
{
    sound = s;
    sound.baseFreq *= exp2f(pitch);
    attack = Samples(s.attack);
    decay_end = attack + Samples(s.ampDecay * exp2f(2 * decay));
    release_end = decay_end + Samples(s.release);
    end = release_end + Samples(.020f);
    pitch_decay = exp(-1.0 / (double(rate) * s.pitchDecay));
    // The original browser's renderKickBuffer uses a fixed 3 ms detector.
    attack_coeff = expf(-1 / (rate * .003f));
    release_coeff = expf(-1 / (rate * s.twisterRecovery));
    lowpass.Init(rate);
    lowpass.SetFreq(s.cutoff);
    lowpass.SetRes(s.resonance);
    lowpass.SetDrive(.3f);
    pos = 0;
    phase = env = sag = 0;
    pitch_env = 1;
    scope = {};
}

void KickVoice::Render(float* left, float* right, size_t size, float dist, float twist)
{
    const float clip = 1 + 16 * Unit(sound.simpleClipDrive * dist);
    const float drive = Unit(sound.overdriveDrive * dist);
    const float fold = (1 + 8 * Unit(sound.wavefolderDrive * dist)) * 1.57079633f;
    const float sat = Unit(sound.saturationDrive * dist);
    for(size_t i = 0; i < size; ++i)
    {
        if(pos >= end)
        {
            left[i] = right[i] = scope.level = 0;
            continue;
        }
        phase += (sound.baseFreq + sound.pitchAmount * pitch_env) / rate;
        if(phase >= 1) phase -= 1;
        pitch_env *= pitch_decay;
        float x = sinf(phase * 6.28318531f) * Amp();
        if(!sound.twisterPost)
            x = Twister(x, twist);
        if(sound.simpleClipOn)
            x = fminf(1, fmaxf(-1, x * clip));
        if(sound.overdriveOn)
            x = Saturate(x, drive);
        if(sound.wavefolderOn)
            x = sinf(x * fold);
        if(sound.saturationOn && !sound.saturationPost)
            x = Saturate(x, sat);
        lowpass.Process(x);
        x = lowpass.Low();
        if(sound.saturationOn && sound.saturationPost)
            x = Saturate(x, sat);
        if(sound.twisterPost)
            x = Twister(x, twist);
        x *= sound.gain;
        left[i] = right[i] = x;

        // Signed peak per 2 ms column at 48 kHz. Keep the trace between hits.
        const unsigned column = pos / 96;
        if(column < 128 && fabsf(x) * 127 > fabsf(scope.trace[column]))
            scope.trace[column] = static_cast<int8_t>(copysignf(Unit(fabsf(x)) * 127, x));
        scope.level = fmaxf(fabsf(x), scope.level * .9996f);
        ++pos;
    }
}

// Seed, Patch SM and USB capture use a single embedded voice.
static KickVoice voice;
void InitKick(float rate) { voice.Init(rate); }
void TriggerKick(const Settings& s, float pitch, float decay) { voice.Trigger(s, pitch, decay); }
void RenderKick(float* l, float* r, size_t n, float dist, float twist)
{
    voice.Render(l, r, n, dist, twist);
}
Scope ReadScope() { return voice.scope; }
