#pragma once
#include <audioclient.h>
#include <avrt.h>
#include <mmdeviceapi.h>
#include <mmreg.h>
#include <algorithm>
#include <atomic>
#include <cmath>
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
    static constexpr UINT32 sampleRate = 48000;
    std::atomic<bool> extraBuffer{false}, attenuate{false}, autoLatency{true};
    std::atomic<unsigned> emptyQueues{0}, overloads{0};
    std::atomic<unsigned> normalMs{30}, extraMs{100};
    std::atomic<int> driverLatencyMs{-1};
    std::atomic<bool> writeFailed{false}, openOk{false};
    float gain = 1;
    HANDLE stop{}, ready{}, started{};
    IMMDeviceEnumerator* enumerator{};
    IMMDevice* device{};
    IAudioClient* client{};
    IAudioRenderClient* render{};
    IAudioClock* clock{};
    UINT64 clockFreq = 0, totalFramesWritten = 0;
    LONGLONG qpcFreq = 10000000;
    long long streamLatencyUs = 0;
    UINT32 bufferFrames = 0, normalFrames = 1440, extraFrames = 4800;
    Hit hits[16]{};
    unsigned current = 0;
    double remaining = 0;
    std::mutex lock;
    Controls controls;
    Scope trace;
    DWORD lastHit = 0;
    std::thread worker;

    long long OutputDelayUs(UINT32 padding)
    {
        const long long padUs = static_cast<long long>(padding) * 1000000LL / sampleRate;
        long long measuredUs = padUs + streamLatencyUs;
        if(clock && clockFreq)
        {
            UINT64 pos = 0, qpcHns = 0;
            if(SUCCEEDED(clock->GetPosition(&pos, &qpcHns)))
            {
                LARGE_INTEGER nowQpc{};
                QueryPerformanceCounter(&nowQpc);
                const double nowHns = double(nowQpc.QuadPart) * 1e7 / double(qpcFreq);
                const double ageUs = qpcHns ? (nowHns - double(qpcHns)) * 0.1 : 0.0;
                const double writtenSec = double(totalFramesWritten) / double(sampleRate);
                const double playedSec = double(pos) / double(clockFreq);
                const double inFlightUs = (writtenSec - playedSec) * 1e6 - ageUs;
                // Allow up to 2 ms sampling skew between GetCurrentPadding and GetPosition
                // before falling back, and clamp the accepted measurement to at least padUs.
                if(std::isfinite(inFlightUs) && inFlightUs >= double(padUs) - 2000.0
                   && inFlightUs <= 500000.0)
                    measuredUs = std::max(padUs, llround(inFlightUs));
            }
        }
        driverLatencyMs = int((measuredUs - padUs + 500) / 1000);
        return autoLatency.load() ? measuredUs : padUs;
    }

    void Fill(float* outBuf, UINT32 frameCount, long long outputDelayUs)
    {
        Controls c;
        {
            std::lock_guard<std::mutex> guard(lock);
            c = controls;
            controls.trigger = false;
        }
        const bool linked = sync.BeginBlock(outputDelayUs, frameCount);
        const float target = attenuate ? .5f : 1.f;
        const float step = (target - gain) / float(frameCount);
        bool overload = false;
        if(linked || !c.repeat) remaining = 0;
        bool played = false;
        for(UINT32 i = 0; i < frameCount; i += 4)
        {
            const UINT32 chunk = frameCount - i < 4 ? frameCount - i : 4;
            const bool pulse = linked ? sync.Tick(int(i), c.repeat) : c.repeat && remaining <= 0;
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
            if(!linked && c.repeat) remaining -= double(chunk);
            float mix[4]{};
            for(auto& hit : hits)
            {
                if(!hit.voice.Active()) continue;
                float l[4], r[4];
                hit.voice.Render(l, r, chunk, hit.dist, hit.twist);
                for(UINT32 j = 0; j < chunk; ++j) mix[j] += l[j];
            }
            for(UINT32 j = 0; j < chunk; ++j)
            {
                gain += step;
                const float out = mix[j] * gain;
                if(fabsf(out) >= 1.f) overload = true;
                outBuf[(i + j) * 2] = outBuf[(i + j) * 2 + 1] = out;
            }
        }
        gain = target;
        if(overload) ++overloads;
        std::lock_guard<std::mutex> guard(lock);
        trace = hits[current].voice.scope;
        if(!hits[current].voice.Active()) trace.level = 0;
        if(played) lastHit = GetTickCount();
    }

    void CloseStream()
    {
        if(client) client->Stop();
        if(clock) { clock->Release(); clock = nullptr; }
        if(render) { render->Release(); render = nullptr; }
        if(client) { client->Release(); client = nullptr; }
        if(device) { device->Release(); device = nullptr; }
        clockFreq = 0;
        totalFramesWritten = 0;
        streamLatencyUs = 0;
        driverLatencyMs = -1;
    }

    bool OpenStream()
    {
        CloseStream();
        if(!enumerator)
        {
            if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                       __uuidof(IMMDeviceEnumerator),
                                       reinterpret_cast<void**>(&enumerator))))
                return false;
        }
        if(FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &device)))
            return false;
        if(FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                   reinterpret_cast<void**>(&client))))
        {
            CloseStream();
            return false;
        }

        REFERENCE_TIME defPeriod = 100000, minPeriod = 0;
        if(FAILED(client->GetDevicePeriod(&defPeriod, &minPeriod)) || defPeriod <= 0)
            defPeriod = 100000;
        const REFERENCE_TIME reqDuration = std::max<REFERENCE_TIME>(1000000, defPeriod * 6);
        WAVEFORMATEX fmt{WAVE_FORMAT_IEEE_FLOAT, 2, sampleRate, sampleRate * 8, 8, 32, 0};
        const DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK
                          | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
                          | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        if(FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, reqDuration, 0, &fmt, nullptr)))
        {
            CloseStream();
            return false;
        }
        if(FAILED(client->GetBufferSize(&bufferFrames)) || !bufferFrames
           || FAILED(client->SetEventHandle(ready))
           || FAILED(client->GetService(__uuidof(IAudioRenderClient),
                                        reinterpret_cast<void**>(&render))))
        {
            CloseStream();
            return false;
        }

        if(SUCCEEDED(client->GetService(__uuidof(IAudioClock),
                                        reinterpret_cast<void**>(&clock))) && clock)
        {
            if(FAILED(clock->GetFrequency(&clockFreq)) || !clockFreq)
            {
                clock->Release();
                clock = nullptr;
                clockFreq = 0;
            }
        }
        REFERENCE_TIME rawLatency = 0;
        if(SUCCEEDED(client->GetStreamLatency(&rawLatency)) && rawLatency > 0)
            streamLatencyUs = rawLatency / 10;
        LARGE_INTEGER freq{};
        if(QueryPerformanceFrequency(&freq) && freq.QuadPart > 0)
            qpcFreq = freq.QuadPart;

        const UINT32 periodFrames = UINT32((defPeriod * sampleRate + 9999999LL) / 10000000LL);
        normalFrames = std::min(bufferFrames, std::max<UINT32>(1440u, periodFrames * 3));
        extraFrames = bufferFrames;
        normalMs = unsigned((normalFrames * 1000ULL + sampleRate / 2) / sampleRate);
        extraMs = unsigned((extraFrames * 1000ULL + sampleRate / 2) / sampleRate);

        const UINT32 initial = extraBuffer ? extraFrames : normalFrames;
        BYTE* data = nullptr;
        if(FAILED(render->GetBuffer(initial, &data))
           || FAILED(render->ReleaseBuffer(initial, AUDCLNT_BUFFERFLAGS_SILENT)))
        {
            CloseStream();
            return false;
        }
        totalFramesWritten = initial;
        ResetEvent(ready);
        if(FAILED(client->Start()))
        {
            CloseStream();
            return false;
        }
        return true;
    }

    bool RecoverStream()
    {
        for(int attempt = 0; attempt < 5; ++attempt)
        {
            if(WaitForSingleObject(stop, attempt ? 150 : 0) == WAIT_OBJECT_0)
                return false;
            if(OpenStream())
            {
                sync.ResetTiming();
                return true;
            }
        }
        writeFailed = true;
        return false;
    }

    void Run()
    {
        const HRESULT comHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        DWORD task = 0;
        HANDLE priority = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
        const bool ok = SUCCEEDED(comHr) && OpenStream();
        openOk = ok;
        SetEvent(started);

        if(ok)
        {
            HANDLE events[] = {stop, ready};
            for(;;)
            {
                const DWORD wait = WaitForMultipleObjects(2, events, FALSE, 2000);
                if(wait == WAIT_OBJECT_0) break;
                if(wait != WAIT_OBJECT_0 + 1 && wait != WAIT_TIMEOUT) break;

                UINT32 padding = 0;
                HRESULT hr = client->GetCurrentPadding(&padding);
                if(hr == AUDCLNT_E_DEVICE_INVALIDATED || hr == AUDCLNT_E_SERVICE_NOT_RUNNING)
                {
                    if(!RecoverStream()) break;
                    continue;
                }
                if(FAILED(hr))
                {
                    writeFailed = true;
                    break;
                }
                if(padding == 0) ++emptyQueues;

                // Keep the WASAPI queue at normalFrames (default ~30 ms) or extraFrames (~100 ms).
                // Shrinking the target lets the extra audio drain naturally without discarding samples.
                const UINT32 target = extraBuffer ? extraFrames : normalFrames;
                if(padding >= target) continue;
                const UINT32 toWrite = std::min(bufferFrames - padding, target - padding);
                if(!toWrite) continue;

                BYTE* data = nullptr;
                hr = render->GetBuffer(toWrite, &data);
                if(SUCCEEDED(hr))
                {
                    const long long delayUs = OutputDelayUs(padding);
                    Fill(reinterpret_cast<float*>(data), toWrite, delayUs);
                    hr = render->ReleaseBuffer(toWrite, 0);
                    if(SUCCEEDED(hr)) totalFramesWritten += toWrite;
                }
                if(hr == AUDCLNT_E_DEVICE_INVALIDATED || hr == AUDCLNT_E_SERVICE_NOT_RUNNING)
                {
                    if(!RecoverStream()) break;
                }
                else if(FAILED(hr))
                {
                    writeFailed = true;
                    break;
                }
            }
        }

        CloseStream();
        if(enumerator) { enumerator->Release(); enumerator = nullptr; }
        if(priority) AvRevertMmThreadCharacteristics(priority);
        if(SUCCEEDED(comHr)) CoUninitialize();
    }

  public:
    LinkSync sync;
    void ToggleBuffer() { extraBuffer = !extraBuffer; }
    void ToggleGain() { attenuate = !attenuate; }
    bool ExtraBuffer() const { return extraBuffer.load(); }
    void SetExtraBuffer(bool value) { extraBuffer = value; }
    bool Attenuate() const { return attenuate.load(); }
    void SetAttenuate(bool value) { attenuate = value; }
    unsigned NormalMs() const { return normalMs.load(); }
    unsigned ExtraMs() const { return extraMs.load(); }
    bool AutoLatency() const { return autoLatency.load(); }
    void SetAutoLatency(bool value) { autoLatency = value; }
    int DriverLatencyMs() const { return driverLatencyMs.load(); }
    void Status(wchar_t (&text)[128]) const
    {
        if(writeFailed) wcscpy_s(text,L"Ljudfel vid skrivning. Starta om Kicki.");
        else swprintf_s(text,L"F2  %u ms    ·    F3  %s dB    ·    Tom kö  %u    ·    Överstyrning  %u",
                        extraBuffer ? extraMs.load() : normalMs.load(), attenuate ? L"−6" : L"0",
                        emptyQueues.load(), overloads.load());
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
        for(auto& h : hits) h.voice.Init(float(sampleRate));
        stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        started = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if(!stop || !ready || !started) return false;
        worker = std::thread(&Playback::Run, this);
        WaitForSingleObject(started, INFINITE);
        CloseHandle(started);
        started = nullptr;
        if(!openOk)
        {
            worker.join();
            return false;
        }
        return true;
    }

    ~Playback()
    {
        if(worker.joinable())
        {
            SetEvent(stop);
            worker.join();
        }
        if(started) CloseHandle(started);
        if(ready) CloseHandle(ready);
        if(stop) CloseHandle(stop);
    }
};
