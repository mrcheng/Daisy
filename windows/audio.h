#pragma once
#include <avrt.h>
#include <mmreg.h>
#include <mutex>
#include <thread>
#include "kicki_render.h"

// The UI only shares short snapshots. No GDI work on the audio thread.
class Playback
{
    struct Controls
    {
        Panel panel;
        int bpm = 80;
        bool repeat = false, trigger = false;
    };
    struct Hit
    {
        KickVoice voice;
        float dist, twist;
    };
    static constexpr int frames = 480;
    static constexpr int count = 5;
    HWAVEOUT device{};
    HANDLE stop{}, ready{};
    WAVEHDR buffers[count]{};
    float samples[count][frames][2]{};
    Hit hits[16]{};
    unsigned current = 0;
    double remaining = 0;
    std::mutex lock;
    Controls controls;
    Scope trace;
    DWORD lastHit = 0;
    std::thread worker;

    void Fill(int index)
    {
        Controls c;
        {
            std::lock_guard<std::mutex> guard(lock);
            c = controls;
            controls.trigger = false;
        }
        if(!c.repeat) remaining = 0;
        bool played = false;
        for(int i = 0; i < frames; i += 4)
        {
            if(c.trigger || (c.repeat && remaining <= 0))
            {
                if(c.trigger) remaining = 0;
                c.trigger = false;
                remaining += 2880000.0 / c.bpm;
                played = true;
                current = (current + 1) % 16;
                Hit& h = hits[current];
                h.dist = c.panel.dist;
                h.twist = c.panel.twist;
                h.voice.Trigger(bank[c.panel.slot].sound, c.panel.pitch, c.panel.decay);
            }
            if(c.repeat) remaining -= 4;
            float mix[4]{};
            for(auto& hit : hits)
            {
                if(!hit.voice.Active()) continue;
                float l[4], r[4];
                hit.voice.Render(l, r, 4, hit.dist, hit.twist);
                for(int j=0; j<4; ++j) mix[j] += l[j];
            }
            for(int j=0; j<4; ++j)
                samples[index][i+j][0] = samples[index][i+j][1] = mix[j];
        }
        std::lock_guard<std::mutex> guard(lock);
        trace = hits[current].voice.scope;
        if(!hits[current].voice.Active()) trace.level = 0;
        if(played) lastHit = GetTickCount();
    }

    void Run()
    {
        DWORD task = 0;
        HANDLE priority = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
        HANDLE events[] = {stop, ready};
        int next = 0;
        while(WaitForMultipleObjects(2, events, FALSE, INFINITE) == WAIT_OBJECT_0 + 1)
        {
            // Several buffers may have completed before this wake-up.
            while(buffers[next].dwFlags & WHDR_DONE)
            {
                Fill(next);
                if(waveOutWrite(device, &buffers[next], sizeof(WAVEHDR))) break;
                next = (next + 1) % count;
            }
        }
        if(priority) AvRevertMmThreadCharacteristics(priority);
    }

  public:
    void Submit(const Panel& panel, int bpm, bool repeat, bool trigger)
    {
        std::lock_guard<std::mutex> guard(lock);
        controls = {panel, bpm, repeat, trigger || controls.trigger};
    }

    Scope Display(DWORD& flash)
    {
        std::lock_guard<std::mutex> guard(lock);
        flash = lastHit;
        return trace;
    }

    bool Open()
    {
        for(auto& h : hits) h.voice.Init(48000);
        stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if(!stop || !ready) return false;
        WAVEFORMATEX fmt{WAVE_FORMAT_IEEE_FLOAT, 2, 48000, 384000, 8, 32, 0};
        if(waveOutOpen(&device, WAVE_MAPPER, &fmt, DWORD_PTR(ready), 0, CALLBACK_EVENT))
            return false;
        waveOutPause(device);
        for(int i=0; i<count; ++i)
        {
            buffers[i].lpData = reinterpret_cast<char*>(samples[i]);
            buffers[i].dwBufferLength = sizeof samples[i];
            if(waveOutPrepareHeader(device, &buffers[i], sizeof(WAVEHDR))
               || waveOutWrite(device, &buffers[i], sizeof(WAVEHDR))) return false;
        }
        worker = std::thread(&Playback::Run, this);
        return waveOutRestart(device) == MMSYSERR_NOERROR;
    }

    ~Playback()
    {
        if(worker.joinable())
        {
            SetEvent(stop);
            worker.join();
        }
        if(device)
        {
            waveOutReset(device);
            for(auto& buffer : buffers) waveOutUnprepareHeader(device,&buffer,sizeof buffer);
            waveOutClose(device);
        }
        if(ready) CloseHandle(ready);
        if(stop) CloseHandle(stop);
    }
};
