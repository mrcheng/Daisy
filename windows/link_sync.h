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
    std::atomic<int> division{1}, offset{0};
    std::atomic<bool> running{false};
    double phase = 0, increment = 0, previous = 0;
    bool tracking = false, follow = false, playing = false, beforeChange = false;
    int lastDivision = -1;
    Micros blockTime{}, transition{}, nextOutput{};

  public:
    bool Enabled() const { return link.isEnabled(); }
    bool Follow() const { return link.isStartStopSyncEnabled(); }
    bool Running() const { return running.load(); }
    int Division() const { return division.load(); }
    int Offset() const { return offset.load(); }
    size_t Peers() const { return link.numPeers(); }
    double Tempo() const { return link.captureAppSessionState().tempo(); }
    void SetDivision(int value) { division = value; }
    void SetOffset(int ms) { offset = ms; }
    void SetFollow(bool value) { link.enableStartStopSync(value); }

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

    bool BeginBlock(unsigned queuedFrames, unsigned blockFrames)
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
        const double steps = 0.5 * (1 << d);
        // Evaluate the timeline when these samples reach the output.
        const auto measured = link.clock().micros() + Micros(queuedFrames * 1000000LL / 48000);
        // Keep adjacent blocks contiguous despite jitter in waveOut notifications.
        // Follow slow clock drift and re-anchor after a stall.
        const auto error = measured - nextOutput;
        const auto output = std::abs(error.count()) > 20000
                          ? measured : nextOutput + error / 32;
        nextOutput = output + Micros(blockFrames * 1000000LL / 48000);
        blockTime = output - Micros(Offset() * 1000);
        phase = state.beatAtTime(blockTime,4.) * steps;
        increment = steps * state.tempo() / (60. * 48000);
        if(d != lastDivision) tracking = false;
        lastDivision = d;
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
        if(!frame) running = play;
        const double now = phase + frame * increment;
        if(!play) { tracking = false; return false; }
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
