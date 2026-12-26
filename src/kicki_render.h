#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kicki_bank.h"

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

void InitKick(float sample_rate);
void TriggerKick(const Settings& sound, float pitch = 0, float decay = 0);
void RenderKick(float* left, float* right, size_t size, float dist, float twist);
Scope ReadScope();
