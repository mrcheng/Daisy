#pragma once
#include <ableton/Link.hpp>
#include <cmath>
#include <atomic>

// Only the Windows output thread calls BeginBlock and Tick. The UI never
// commits tempo, beat or transport changes to a running Link session.
class LinkSync
{
    using Micros = std::chrono::microseconds;
    ableton::Link link{120};
    std::atomic<int> division{1}, quantum{4}, offset{0};
    std::atomic<bool> running{false};
    double phase = 0, increment = 0, previous = 0;
    bool tracking = false, follow = false, playing = false, beforeChange = false;
    bool paramChanged = false;
    int lastDivision = -1, lastQuantum = 4, lastOffset = 0;
    Micros blockTime{}, transition{}, nextOutput{};

  public:
    bool Enabled() const { return link.isEnabled(); }
    bool Follow() const { return link.isStartStopSyncEnabled(); }
    bool Running() const { return running.load(); }
    int Division() const { return division.load(); }
    int Quantum() const { return quantum.load(); }
    int Offset() const { return offset.load(); }
    size_t Peers() const { return link.numPeers(); }
    double Tempo() const { return link.captureAppSessionState().tempo(); }
    void SetDivision(int value) { division = value < 0 ? 0 : value > 3 ? 3 : value; }
    void SetQuantum(int value) { quantum = value < 1 ? 1 : value > 32 ? 32 : value; }
    void SetOffset(int ms) { offset = ms < -50 ? -50 : ms > 50 ? 50 : ms; }
    void SetFollow(bool value) { link.enableStartStopSync(value); }
    void ResetTiming() { tracking = false; paramChanged = false; nextOutput = Micros{}; }

    void Enable(bool value, int localBpm)
    {
        if(value && !Enabled())
        {
            auto state = link.captureAppSessionState();
            state.setTempo(localBpm,link.clock().micros());
            link.commitAppSessionState(state);
        }
        link.enable(value);
    }

    bool BeginBlock(long long outputDelayUs, unsigned blockFrames)
    {
        if(!Enabled())
        {
            tracking = false;
            nextOutput = Micros{};
            running = false;
            return false;
        }
        const auto state = link.captureAudioSessionState();
        const int d = Division();
        const int q = Quantum();
        const int o = Offset();
        const double steps = 0.5 * (1 << d);
        // Evaluate the timeline when these samples reach the hardware output.
        const auto measured = link.clock().micros() + Micros(outputDelayUs);
        // Keep adjacent blocks contiguous despite jitter in audio notifications.
        // Follow slow clock drift and re-anchor after a stall.
        const auto error = measured - nextOutput;
        const auto output = std::abs(error.count()) > 20000
                          ? measured : nextOutput + error / 32;
        nextOutput = output + Micros(blockFrames * 1000000LL / 48000);
        blockTime = output - Micros(o * 1000);
        phase = state.beatAtTime(blockTime, double(q)) * steps;
        increment = steps * state.tempo() / (60. * 48000);
        paramChanged = d != lastDivision || q != lastQuantum || o != lastOffset;
        lastDivision = d;
        lastQuantum = q;
        lastOffset = o;
        follow = Follow();
        if(state.timeForIsPlaying() != transition)
        {
            beforeChange = playing;
            transition = state.timeForIsPlaying();
        }
        playing = state.isPlaying();
        return true;
    }

    bool Tick(int frame, bool localLoop)
    {
        const bool play = follow
            ? (blockTime + Micros(frame * 1000000LL / 48000) >= transition
               ? playing : beforeChange)
            : localLoop;
        if(!frame || play != running.load(std::memory_order_relaxed))
            running.store(play, std::memory_order_relaxed);
        const double now = phase + frame * increment;
        if(!play) { tracking = false; paramChanged = false; return false; }
        if(paramChanged)
        {
            paramChanged = false;
            // Re-anchor smoothly when an intentional Offset/Division/Quantum change
            // jumps the phase (avoids spurious forward kicks or backward freezes),
            // while keeping continuous boundary hits intact if phase did not jump.
            if(tracking && (now <= previous || now - previous > 16 * increment))
                previous = now;
        }
        if(!tracking || std::abs(now-previous) > .5)
        {
            previous = now - 4*increment;
            tracking = true;
        }
        // A small backwards timestamp correction must not retrigger a beat.
        if(now <= previous) return false;
        const bool hit = std::floor(now) > std::floor(previous);
        previous = now;
        return hit;
    }
};
