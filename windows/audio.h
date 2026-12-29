#pragma once
#include <avrt.h>
#include <mmreg.h>
#include <atomic>
#include <mutex>
#include <thread>
#include "kicki_render.h"
#include "link_sync.h"

// The UI only shares short snapshots. No GDI work on the audio thread.
class Playback
{
    struct Controls
    {
        Panel panel;
        Settings sound;
        int bpm = 80;
        bool repeat = false, trigger = false;
    };
    struct Hit
    {
        KickVoice voice;
        float dist, twist;
    };
    static constexpr int frames = 480;
    static constexpr int normal = 5, count = 10;
    std::atomic<bool> extraBuffer{false}, attenuate{false};
    std::atomic<unsigned> emptyQueues{0}, overloads{0};
    std::atomic<bool> writeFailed{false};
    float gain = 1;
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

    void Fill(int index, unsigned queued)
    {
        Controls c;
        {
            std::lock_guard<std::mutex> guard(lock);
            c = controls;
            controls.trigger = false;
        }
        const bool linked = sync.BeginBlock(queued * frames,frames);
        const float target = attenuate ? .5f : 1.f;
        const float step = (target - gain) / frames;
        bool overload = false;
        if(linked || !c.repeat) remaining = 0;
        bool played = false;
        for(int i = 0; i < frames; i += 4)
        {
            const bool pulse = linked ? sync.Tick(i,c.repeat) : c.repeat && remaining <= 0;
            if(c.trigger || pulse)
            {
                if(c.trigger) remaining = 0;
                c.trigger = false;
                if(!linked) remaining += 2880000.0 / c.bpm;
                played = true;
                current = (current + 1) % 16;
                Hit& h = hits[current];
                h.dist = c.panel.dist;
                h.twist = c.panel.twist;
                h.voice.Trigger(c.sound, c.panel.pitch, c.panel.decay);
            }
            if(!linked && c.repeat) remaining -= 4;
            float mix[4]{};
            for(auto& hit : hits)
            {
                if(!hit.voice.Active()) continue;
                float l[4], r[4];
                hit.voice.Render(l, r, 4, hit.dist, hit.twist);
                for(int j=0; j<4; ++j) mix[j] += l[j];
            }
            for(int j=0; j<4; ++j)
            {
                gain += step;
                const float out = mix[j] * gain;
                if(fabsf(out) >= 1.f) overload = true;
                samples[index][i+j][0] = samples[index][i+j][1] = out;
            }
        }
        gain = target;
        if(overload) ++overloads;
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
        int next = normal;
        while(WaitForMultipleObjects(2, events, FALSE, INFINITE) == WAIT_OBJECT_0 + 1)
        {
            // Refill in submission order. Shrinking the queue lets it drain
            // naturally, without discarding any already rendered audio.
            unsigned queued = 0;
            for(const auto& b : buffers)
                if(b.dwFlags & WHDR_INQUEUE) ++queued;
            if(!queued) ++emptyQueues;
            const unsigned target = extraBuffer ? count : normal;
            while(queued < target)
            {
                Fill(next,queued);
                if(waveOutWrite(device, &buffers[next], sizeof(WAVEHDR)))
                {
                    writeFailed = true;
                    break;
                }
                ++queued;
                next = (next + 1) % count;
            }
        }
        if(priority) AvRevertMmThreadCharacteristics(priority);
    }

  public:
    LinkSync sync;
    void ToggleBuffer() { extraBuffer = !extraBuffer; SetEvent(ready); }
    void ToggleGain() { attenuate = !attenuate; }
    void Status(wchar_t (&text)[128]) const
    {
        if(writeFailed) wcscpy_s(text,L"Ljudfel vid skrivning. Starta om Kicki.");
        else swprintf_s(text,L"F2  %d ms    ·    F3  %s dB    ·    Tom kö  %u    ·    Överstyrning  %u",
                        extraBuffer ? 100 : 50, attenuate ? L"−6" : L"0",
                        emptyQueues.load(),overloads.load());
    }
    void Submit(const Panel& panel, const Settings& sound, int bpm, bool repeat, bool trigger)
    {
        std::lock_guard<std::mutex> guard(lock);
        controls = {panel, sound, bpm, repeat, trigger || controls.trigger};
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
               || (i<normal && waveOutWrite(device, &buffers[i], sizeof(WAVEHDR)))) return false;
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
