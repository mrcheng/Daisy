#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kicki_bank.h"
#include "Filters/svf.h"

struct Panel
{
    unsigned slot = 0;
    float dist = bank[0].sound.masterDist;
    float twist = bank[0].sound.masterTwister;
    float pitch = 0, decay = 0; // normalized bipolar CV
    void Select(unsigned index)
    {
        slot = index;
        dist = bank[index].sound.masterDist;
        twist = bank[index].sound.masterTwister;
    }
};

struct Scope
{
    int8_t trace[128] = {};
    float level = 0;
};

class KickVoice
{
  public:
    void Init(float sample_rate);
    void Trigger(const Settings& s, float pitch, float decay);
    void Render(float* left, float* right, size_t size, float dist, float twist);
    bool Active() const { return pos < end; }
    Scope scope;

  private:
    uint32_t Samples(float sec);
    float Amp();
    float Twister(float x, float master);
    Settings sound;
    daisysp::Svf lowpass;
    float rate;
    double phase, pitch_env, pitch_decay;
    float env, sag, attack_coeff, release_coeff;
    uint32_t pos, attack, decay_end, release_end, end;
};

void InitKick(float sample_rate);
void TriggerKick(const Settings& sound, float pitch = 0, float decay = 0);
void RenderKick(float* left, float* right, size_t size, float dist, float twist);
Scope ReadScope();
