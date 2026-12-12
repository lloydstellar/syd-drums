#include "Engine.h"

namespace syd
{
Engine::Engine(bool referenceMode) : reference_(referenceMode), output_(referenceMode)
{
    busEnabled_.fill(true);
    output_.setMaster(global_.masterLevel);
    for (int ch = 0; ch < kNumChannels; ++ch)
        for (const auto& info : paramTable())
            applyParam(ch, info.id);
}

void Engine::setParam(int ch, Param p, int value)
{
    const auto& info = paramInfo(p);
    value = value < 0 ? 0 : (value > info.maxValue ? info.maxValue : value);
    params_[size_t(ch)][p] = value;
    applyParam(ch, p);
}

void Engine::setProgram(const Program& program)
{
    for (int ch = 0; ch < kNumChannels; ++ch)
        for (const auto& info : paramTable())
            setParam(ch, info.id, program.channels[size_t(ch)][info.id]);
}

void Engine::setMasterLevel(int value)
{
    global_.masterLevel = value < 0 ? 0 : (value > 127 ? 127 : value);
    output_.setMaster(global_.masterLevel);
}

// Recompute the words that depend on parameter p.
void Engine::applyParam(int ch, Param p)
{
    const ChannelParams& cp = params_[size_t(ch)];
    switch (p)
    {
    case Param::Mix:
    case Param::NoiseFilterType:
        toneGain_[size_t(ch)] = mix::toneGain(cp[Param::Mix]);
        noiseWord_[size_t(ch)] = mix::noiseWord(cp[Param::Mix], FilterType(cp[Param::NoiseFilterType]));
        break;
    case Param::DistAmount:
    case Param::DistType:
        dist_[size_t(ch)].set(cp[Param::DistAmount], DistType(cp[Param::DistType]));
        break;
    case Param::EqFreq:
    case Param::EqGain:
        eq_[size_t(ch)].set(cp[Param::EqFreq], cp[Param::EqGain]);
        break;
    case Param::Level:
        output_.setLevel(ch, cp[Param::Level]);
        break;
    case Param::Pan:
        output_.setPan(ch, cp[Param::Pan]);
        break;
    default:
        break; // parameters of blocks that are not built yet
    }
}

void Engine::setMute(int ch, bool on)
{
    state_[size_t(ch)].mute = on;
    updateMutes();
}

void Engine::setSolo(int ch, bool on)
{
    state_[size_t(ch)].solo = on;
    updateMutes();
}

// When any channel is soloed, the channels without Solo count as muted (parameters.md 3.8).
void Engine::updateMutes()
{
    bool anySolo = false;
    for (const auto& s : state_)
        anySolo = anySolo || s.solo;
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        const auto& s = state_[size_t(ch)];
        output_.setMuted(ch, s.mute || (anySolo && !s.solo));
    }
}

void Engine::setOutput(int ch, int bus) { state_[size_t(ch)].output = bus < 0 || bus >= kNumBuses ? 0 : bus; }

void Engine::setBusEnabled(int bus, bool on)
{
    if (bus > 0 && bus < kNumBuses)
        busEnabled_[size_t(bus)] = on;
}

int Engine::resolvedBus(int ch) const
{
    const int b = state_[size_t(ch)].output;
    return busEnabled_[size_t(b)] ? b : 0;
}

void Engine::renderFrame(FrameOutput& out, const TailInput* inject, FrameTaps* taps)
{
    // 2. Channel tails. Each channel's new EQ output is kept apart from y_, which the output
    //    sum below still needs from the previous frame.
    std::array<fx::Acc, kNumChannels> yNew {};
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        const TailInput in = inject ? inject[ch] : TailInput {};
        const fx::Acc sum = tailSum(in.tone, in.noiseTap, in.noiseShift);
        const fx::Acc dist = dist_[size_t(ch)].process(sum);
        const fx::Acc x = clickInsert(dist, in.click);
        yNew[size_t(ch)] = eq_[size_t(ch)].process(x);
        if (taps)
        {
            taps->sum[size_t(ch)] = sum;
            taps->dist[size_t(ch)] = dist;
            taps->tail[size_t(ch)] = x;
            taps->eq[size_t(ch)] = yNew[size_t(ch)];
        }
    }

    // 3. Output from the previous frame's EQ outputs and the current smoothed gains.
    std::array<int, kNumChannels> bus {};
    for (int ch = 0; ch < kNumChannels; ++ch)
        bus[size_t(ch)] = resolvedBus(ch);
    output_.mix(y_, bus, out);
    y_ = yNew;

    // 4. Counter and task groups. Only the Fs/4 smoothers exist so far.
    ++counter_;
    if ((counter_ & 3) == 2)
        output_.tickSmoothers();
}
} // namespace syd
