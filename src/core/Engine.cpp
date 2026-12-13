#include "Engine.h"

#include "Tables.h"

#include <cmath>

namespace syd
{
namespace
{
// Echo Division in beats (echo.md 2).
constexpr double kDivisionBeats[11] = { 2.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0, 0.125 };

bool isNoiseEnvParam(Param p)
{
    return p == Param::NoiseAttack || p == Param::NoiseAtkMode || p == Param::NoiseDecayType || p == Param::NoiseDecay
           || p == Param::NoiseDecLo;
}
} // namespace

Engine::Engine(bool referenceMode) : reference_(referenceMode), output_(referenceMode)
{
    busEnabled_.fill(true);
    pending_.reserve(256);
    notes_.reserve(256);
    repeats_.reserve(EchoList::kCapacity);
    starts_.reserve(256 + EchoList::kCapacity); // the notes and the echo repeats of one frame
    output_.setMaster(global_.masterLevel);
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        midi_[size_t(ch)].note = 36 + ch;
        midi_[size_t(ch)].chromaticChannel = ch + 1;
        for (const auto& info : paramTable())
            applyParam(ch, info.id, -1);
        latch(ch); // initial envelope block, filter env and click words, without a live-edit reload
        tone_[size_t(ch)].set(toneSettings(ch));
    }
}

// ---------------------------------------------------------------------------------- parameters

void Engine::setParam(int ch, Param p, int value)
{
    const auto& info = paramInfo(p);
    value = value < 0 ? 0 : (value > info.maxValue ? info.maxValue : value);
    const int old = params_[size_t(ch)][p];
    params_[size_t(ch)][p] = value;
    applyParam(ch, p, old);
}

void Engine::setProgram(const Program& program)
{
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        // Reference mode loads like the reference renderer: Wave first and switched at once,
        // then the other parameters act on the new model (tone-common.md 2.1). Normal mode
        // takes Wave through the fade like any other change.
        const auto& cp = program.channels[size_t(ch)];
        if (reference_)
        {
            setParam(ch, Param::ToneWave, cp[Param::ToneWave]);
            tone_[size_t(ch)].finishWaveSwitch();
        }
        for (const auto& info : paramTable())
            if (!(reference_ && info.id == Param::ToneWave))
                setParam(ch, info.id, cp[info.id]);
    }
}

void Engine::finishWaveSwitches()
{
    for (auto& t : tone_)
        t.finishWaveSwitch();
}

void Engine::setMasterLevel(int value)
{
    global_.masterLevel = value < 0 ? 0 : (value > 127 ? 127 : value);
    output_.setMaster(global_.masterLevel);
}

NoiseEnvSettings Engine::envSettings(int ch) const
{
    const ChannelParams& cp = params_[size_t(ch)];
    NoiseEnvSettings s;
    s.mode = cp[Param::NoiseAtkMode];
    s.attack = cp[Param::NoiseAttack];
    s.decay = cp[Param::NoiseDecay];
    s.decayType = cp[Param::NoiseDecayType];
    s.decLo = cp[Param::NoiseDecLo];
    return s;
}

ToneSettings Engine::toneSettings(int ch) const
{
    const ChannelParams& cp = params_[size_t(ch)];
    ToneSettings s;
    s.code = waveCodeFromIndex(cp[Param::ToneWave]);
    s.spectra = cp[Param::ToneSpectra];
    s.timbre = cp[Param::ToneTimbre];
    s.timbEnv = cp[Param::ToneTimbEnv];
    s.timbDec = cp[Param::ToneTimbDec];
    s.punch = cp[Param::TonePunch];
    s.decayType = cp[Param::ToneDecayType];
    s.decay = cp[Param::ToneDecay];
    s.decLo = cp[Param::ToneDecLo];
    s.pitch = cp[Param::TonePitch];
    s.bend = cp[Param::ToneBend];
    s.bendTime = cp[Param::ToneBendTime];
    return s;
}

// Normal mode: the hit-shaping parameters are read at each trigger (parameters.md, Read = hit).
void Engine::latch(int ch)
{
    const ChannelParams& cp = params_[size_t(ch)];
    tone_[size_t(ch)].finishWaveSwitch(); // a hit always plays the wave that is set
    tone_[size_t(ch)].set(toneSettings(ch));
    noiseCh_[size_t(ch)].setEnvSettings(envSettings(ch), false);
    noiseCh_[size_t(ch)].setFilterEnv(cp[Param::NoiseFilterEnv]);
    click_[size_t(ch)].set(cp[Param::ClickType], cp[Param::ClickLevel]);
}

// Recompute the words that depend on parameter p. In reference mode the hit-shaping parameters
// act at once (envelopes.md 11); in normal mode they wait for the next trigger.
void Engine::applyParam(int ch, Param p, int old)
{
    const ChannelParams& cp = params_[size_t(ch)];
    NoiseChannel& nc = noiseCh_[size_t(ch)];
    if (isNoiseEnvParam(p))
    {
        if (old < 0)
            return; // construction: latch() builds the block
        // Switching Dec Lo OFF only sets its weight to 0 at the next trigger (envelopes.md 11).
        if (reference_)
            nc.setEnvSettings(envSettings(ch), !(p == Param::NoiseDecLo && cp[p] == 0));
        return;
    }
    switch (p)
    {
    case Param::ToneWave:
        // Reference mode: every Wave write starts the original's deferred switch. Normal mode:
        // a new wave fades the sounding note out and switches after a fixed time, or at the
        // next hit if that comes first (tone-common.md 2.1).
        if (old < 0)
            break;
        if (reference_)
            tone_[size_t(ch)].set(toneSettings(ch), ToneChannel::touchedBy(p, cp[p]));
        else if (waveCodeFromIndex(cp[p]) != tone_[size_t(ch)].targetCode())
            tone_[size_t(ch)].changeWave(waveCodeFromIndex(cp[p]), ToneChannel::kNormalSwitchFrames, true);
        break;
    case Param::ToneTimbEnv:
    case Param::ToneTimbDec:
    case Param::TonePunch:
    case Param::ToneDecayType:
    case Param::ToneDecay:
    case Param::ToneDecLo:
    case Param::TonePitch:
    case Param::ToneBend:
    case Param::ToneBendTime:
        // hit-shaping: at once in reference mode (tone-common.md 10), else at the next trigger
        if (reference_ && old >= 0)
            tone_[size_t(ch)].set(toneSettings(ch), ToneChannel::touchedBy(p, cp[p]));
        break;
    case Param::ToneSpectra:
    case Param::ToneTimbre:
        if (old >= 0)
        {
            // live in both modes; in normal mode the other tone words stay as latched
            if (reference_)
                tone_[size_t(ch)].set(toneSettings(ch), ToneChannel::touchedBy(p, cp[p]));
            else
            {
                ToneSettings s = tone_[size_t(ch)].settings();
                s.code = tone_[size_t(ch)].targetCode(); // not a Wave write
                s.spectra = cp[Param::ToneSpectra];
                s.timbre = cp[Param::ToneTimbre];
                tone_[size_t(ch)].set(s);
            }
        }
        break;
    case Param::Mix:
    case Param::NoiseFilterType:
        toneGain_[size_t(ch)] = mix::toneGain(cp[Param::Mix]);
        tone_[size_t(ch)].setGain(toneGain_[size_t(ch)]);
        noiseWord_[size_t(ch)] = mix::noiseWord(cp[Param::Mix], FilterType(cp[Param::NoiseFilterType]));
        nc.setNoiseWord(noiseWord_[size_t(ch)]);
        if (p == Param::NoiseFilterType)
            nc.setFilterType(FilterType(cp[p]));
        break;
    case Param::NoiseFilterFreq: nc.setFilterFreq(cp[p]); break;
    case Param::NoiseFilterRes: nc.setFilterRes(cp[p]); break;
    case Param::NoiseFilterEnv:
        if (reference_)
            nc.setFilterEnv(cp[p]);
        break;
    case Param::ClickLevel:
    case Param::ClickType:
        if (reference_)
            click_[size_t(ch)].set(cp[Param::ClickType], cp[Param::ClickLevel]);
        break;
    case Param::EchoFeedback:
        // Moving between feedback mode and repeat mode removes the channel's records (echo.md 4).
        if (echo::repeatMode(old) != echo::repeatMode(cp[p]))
            purgeEcho(ch);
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
        break; // tone parameters (next step), echo amount and mute group (read when used)
    }
}

void Engine::setEchoTempo(int stored) { global_.echoTempo = stored < 0 ? 0 : (stored > 570 ? 570 : stored); }

void Engine::setEchoDivision(int index) { global_.echoDivision = index < 0 ? 0 : (index > 10 ? 10 : index); }

void Engine::setHostTempo(double bpm, bool valid)
{
    hostValid_ = valid && bpm > 0;
    if (hostValid_)
        hostBpm_ = bpm;
}

void Engine::setMidiChannel(int ch) { global_.midiChannel = ch < 0 ? 0 : (ch > 16 ? 16 : ch); }

// --------------------------------------------------------------------------- strip and routing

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

// ------------------------------------------------------------------------------- MIDI and notes

void Engine::setMidiNote(int ch, int note) { midi_[size_t(ch)].note = note < 0 ? 0 : (note > 127 ? 127 : note); }

void Engine::setVelocityCurve(int ch, int curve) { midi_[size_t(ch)].curve = curve < 0 ? 0 : (curve > 5 ? 5 : curve); }

void Engine::setChromatic(int ch, bool on) { midi_[size_t(ch)].chromatic = on; }

void Engine::setChromaticChannel(int ch, int midiCh)
{
    midi_[size_t(ch)].chromaticChannel = midiCh < 1 ? 1 : (midiCh > 16 ? 16 : midiCh);
}

void Engine::setLearn(int ch, bool armed) { midi_[size_t(ch)].learn = armed; }

void Engine::noteOn(int ch, int velocity)
{
    if (ch < 0 || ch >= kNumChannels || velocity <= 0)
        return;
    trigger(ch, velocity > 127 ? 127 : velocity, 0);
}

// voice.md 2: chromatic channels claim their MIDI channel; the note map listens on the global
// MIDI channel (or all of them) to every MIDI channel that no chromatic channel claims.
void Engine::noteOnNote(int midiNote, int velocity, int midiChannel)
{
    if (velocity <= 0 || midiNote < 0 || midiNote > 127)
        return;
    if (velocity > 127)
        velocity = 127;
    bool claimed = false;
    for (int ch = 0; ch < kNumChannels; ++ch)
        if (midi_[size_t(ch)].chromatic && midi_[size_t(ch)].chromaticChannel == midiChannel)
        {
            claimed = true;
            trigger(ch, velocity, 2 * (midiNote - 60));
        }
    if (claimed || (global_.midiChannel != 0 && global_.midiChannel != midiChannel))
        return;
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        auto& m = midi_[size_t(ch)];
        if (m.learn)
        {
            m.note = midiNote;
            m.learn = false;
        }
        // A chromatic channel listens only on its own MIDI channel (decision 4), not to the note map.
        if (m.note == midiNote && !m.chromatic)
            trigger(ch, velocity, 0);
    }
}

void Engine::trigger(int ch, int vel7, int32_t pitch)
{
    if (!reference_)
    {
        // More note-ons in one frame than the reserved list holds (256) are dropped, so the
        // audio thread never allocates; nobody hears the difference in a burst that dense.
        if (pending_.size() >= pending_.capacity())
            return;
        hitCount_[size_t(ch)].fetch_add(1, std::memory_order_relaxed);
        pending_.push_back({ ch, vel7, pitch });
        return;
    }
    hitCount_[size_t(ch)].fetch_add(1, std::memory_order_relaxed);
    if (clocks_.serialiseEvents)
        eventQueue_.push_back({ ch, vel7, pitch });
    else
    {
        midiSlot_[size_t(ch)] = vel7;
        pitchOffset_[size_t(ch)] = pitch;
        tone_[size_t(ch)].setPitchOffset(pitch);
    }
}

int32_t Engine::applyCurve(int ch, int32_t v) const
{
    const int c = midi_[size_t(ch)].curve;
    if (c == 0)
        return v;
    const auto& T = Tables::get().velCurve[size_t(c - 1)];
    const int i = v >> 10;
    const int32_t f = (v & 1023) << 6;
    return T[size_t(i)] + int32_t((int64_t(T[size_t(i + 1)] - T[size_t(i)]) * f) >> 16);
}

// ------------------------------------------------------------------------------- voice start

// voice.md 5: a hit from MIDI or the audition.
void Engine::startHit(int ch, int vel7)
{
    const int32_t v = applyCurve(ch, vel7 * 256);
    if (vel7 >= 17)
        choke(ch);

    // echo record for this hit
    int32_t vel = 0, rem = 0;
    echo::recordForHit(v, params_[size_t(ch)][Param::EchoFeedback], vel, rem);
    if (reference_)
    {
        EchoRing::Record r;
        r.ch = ch;
        r.rem = rem;
        r.pitch = pitchOffset_[size_t(ch)];
        r.vel = vel;
        r.due = uint16_t(echoTicks_ + echoTicksPerRepeat());
        echoRing_.push(r);
    }
    else
        echoList_.append({ ch, vel, rem, pitchOffset_[size_t(ch)], (frames_ << 32) + echoInterval() });

    if (!reference_)
        latch(ch);
    tone_[size_t(ch)].setPitchOffset(pitchOffset_[size_t(ch)]);
    tone_[size_t(ch)].trigger(v, *random_, ch);
    noiseCh_[size_t(ch)].trigger(v, false);
    click_[size_t(ch)].trigger(v);
    starts_.push_back({ ch, v, false });
}

// An echo repeat: steps 4 to 7 of voice.md 5.
void Engine::startEcho(const EchoTrigger& t)
{
    if (!reference_)
    {
        pitchOffset_[size_t(t.ch)] = t.pitch;
        latch(t.ch);
    }
    tone_[size_t(t.ch)].setPitchOffset(pitchOffset_[size_t(t.ch)]);
    tone_[size_t(t.ch)].trigger(t.vel, *random_, t.ch);
    noiseCh_[size_t(t.ch)].trigger(t.vel, true);
    click_[size_t(t.ch)].trigger(t.vel);
    starts_.push_back({ t.ch, t.vel, true });
}

// voice.md 7.
void Engine::choke(int ch)
{
    if (!params_[size_t(ch)][Param::MuteGroup])
        return;
    int members = 0;
    for (int m = 0; m < kNumChannels; ++m)
        members += params_[size_t(m)][Param::MuteGroup] ? 1 : 0;
    for (int m = 0; m < kNumChannels; ++m)
    {
        if (m == ch)
            continue;
        if (members == 1)
            purgeEcho(m);
        else if (params_[size_t(m)][Param::MuteGroup])
        {
            noiseCh_[size_t(m)].choke();
            tone_[size_t(m)].choke();
            purgeEcho(m);
        }
    }
}

void Engine::purgeEcho(int ch)
{
    if (reference_)
        echoRing_.purge(ch);
    else
        echoList_.purge(ch);
}

EchoChannelParams Engine::echoParams(int ch) const
{
    return { params_[size_t(ch)][Param::EchoFeedback], params_[size_t(ch)][Param::EchoAmount] };
}

// Normal mode: frames per repeat with 32 fractional bits (echo.md 2 and 5).
uint64_t Engine::echoInterval() const
{
    const bool sync = global_.echoSync;
    const double beats = sync ? kDivisionBeats[global_.echoDivision] : 1.0;
    const double bpm = sync && hostValid_ ? hostBpm_ : double(echo::bpm(global_.echoTempo));
    const double frames = beats * 60.0 * kFs / bpm;
    return uint64_t(std::llround(std::ldexp(frames, 32)));
}

// Reference mode: 749.9423 Hz ticks per repeat (echo.md 7).
int Engine::echoTicksPerRepeat() const { return 45000 / echo::bpm(global_.echoTempo); }

// ------------------------------------------------------------------------------- task groups

// The task group of channel ch for its new counter value n (README, frame grid).
void Engine::runGroup(int ch, uint16_t n)
{
    NoiseChannel& nc = noiseCh_[size_t(ch)];
    Click& ck = click_[size_t(ch)];
    ToneChannel& tn = tone_[size_t(ch)];
    if (n & 1)
    {
        nc.tick();
        ck.tickF2();
        tn.tickF2();
    }
    else if ((n & 3) == 2)
    {
        ck.tickF4();
        tn.tickF4();
    }
    else if ((n & 15) == 8)
    {
        ck.tickF16();
        tn.tickF16();
    }
    else if ((n & 31) == 16)
    {
        nc.gateAndUpdate();
        tn.tickF32();
    }
    else if ((n & 255) == 128)
    {
        tn.tickF256();
        nc.renormUp();
    }
}

// Normal mode, at the start of a frame: task groups, then note starts and due echo repeats at
// this boundary. A channel that starts a voice has its counter moved to 8 (mod 16) first and
// runs the Fs/16 group instead of its own (README, per-channel counters).
void Engine::boundaryNormal()
{
    const uint64_t now = frames_ << 32;
    std::array<bool, kNumChannels> starting {};
    for (const auto& p : pending_)
        starting[size_t(p.ch)] = true;
    for (int ch = 0; ch < kNumChannels; ++ch)
        if (echoList_.anyDue(now, ch))
            starting[size_t(ch)] = true;

    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        tone_[size_t(ch)].waveTick(); // deferred wave switch, counted in frames
        uint16_t& n = chCounter_[size_t(ch)];
        if (starting[size_t(ch)])
            n = uint16_t(n + 8 - (n & 15));
        runGroup(ch, n);
    }

    notes_.swap(pending_); // both keep their reserved capacity
    pending_.clear();
    for (const auto& p : notes_)
    {
        pitchOffset_[size_t(p.ch)] = p.pitch;
        startHit(p.ch, p.vel7);
    }
    repeats_.clear();
    echoList_.process(
        now, [this](int ch) { return echoParams(ch); }, [this] { return echoInterval(); },
        [&](const EchoTrigger& t) { repeats_.push_back(t); });
    for (const auto& t : repeats_)
        startEcho(t);
}

// Reference mode, after a frame: task groups, the slot scan at counters 8 (mod 16), then the
// control clocks that fall on this boundary.
void Engine::boundaryReference()
{
    for (int ch = 0; ch < kNumChannels; ++ch)
        runGroup(ch, chCounter_[size_t(ch)]);

    if ((counter_ & 15) == 8)
    {
        for (int ch = 0; ch < kNumChannels; ++ch)
            if (int v = midiSlot_[size_t(ch)])
            {
                midiSlot_[size_t(ch)] = 0;
                startHit(ch, v);
            }
        for (int ch = 0; ch < kNumChannels; ++ch)
            if (int32_t v = echoSlot_[size_t(ch)])
            {
                echoSlot_[size_t(ch)] = 0;
                startEcho({ ch, v, pitchOffset_[size_t(ch)] });
            }
    }

    const int64_t now = int64_t(frames_) * 256;
    for (;;)
    {
        // the earliest pending tick (event clock only when it is in use)
        int64_t t = nextEchoTick_;
        int which = 1;
        if (nextEchoPop_ < t)
        {
            t = nextEchoPop_;
            which = 2;
        }
        if (clocks_.serialiseEvents && nextEvent_ < t)
        {
            t = nextEvent_;
            which = 0;
        }
        if (t > now)
            break;
        if (which == 0)
        {
            nextEvent_ += RefClocks::kEventPeriod;
            if (!eventQueue_.empty())
            {
                const Pending e = eventQueue_.front();
                eventQueue_.pop_front();
                midiSlot_[size_t(e.ch)] = e.vel7;
                pitchOffset_[size_t(e.ch)] = e.pitch;
                tone_[size_t(e.ch)].setPitchOffset(e.pitch);
            }
        }
        else if (which == 1)
        {
            nextEchoTick_ += RefClocks::kEchoTickPeriod;
            ++echoTicks_;
            // the wave clock: a soft timer of the original's main loop on this time base
            if (int16_t(uint16_t(waveDue_ - echoTicks_)) < 0)
            {
                waveDue_ = uint16_t(echoTicks_ + 3);
                for (auto& t : tone_)
                    t.waveTick();
            }
        }
        else
        {
            nextEchoPop_ += RefClocks::kEchoPopPeriod;
            EchoTrigger e {};
            if (echoRing_.tick(echoTicks_, echoTicksPerRepeat(), [this](int ch) { return echoParams(ch); }, e))
            {
                pitchOffset_[size_t(e.ch)] = e.pitch;
                tone_[size_t(e.ch)].setPitchOffset(e.pitch);
                echoSlot_[size_t(e.ch)] = e.vel;
            }
        }
    }
}

void Engine::setReferenceClocks(const RefClocks& c)
{
    clocks_ = c;
    nextEvent_ = c.eventPhase;
    nextEchoTick_ = c.echoTickPhase;
    nextEchoPop_ = c.echoPopPhase;
    waveDue_ = c.waveDue;
}

// ---------------------------------------------------------------------------------- one frame

void Engine::renderFrame(FrameOutput& out, const TailInput* inject, FrameTaps* taps)
{
    starts_.clear();
    if (!reference_)
        boundaryNormal();

    // 1. Noise words. Reference mode always uses the two shared streams.
    noise_.step();
    const bool independent = global_.independentNoise && !reference_;
    for (int ch = 0; ch < kNumChannels; ++ch)
        lastWord_[size_t(ch)] = noise_.word(ch, independent);

    // 2. Channels: noise path, tail (with the click of the previous frame), then the click.
    //    Each channel's new EQ output is kept apart from y_, which the output sum below still
    //    needs from the previous frame.
    std::array<fx::Acc, kNumChannels> yNew {};
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        NoiseChannel& nc = noiseCh_[size_t(ch)];
        nc.process(lastWord_[size_t(ch)]);
        const fx::Acc tone = tone_[size_t(ch)].process();
        TailInput in { tone, nc.tap(), nc.shift(), click_[size_t(ch)].output() };
        if (inject)
            in = inject[ch];
        const fx::Acc sum = tailSum(in.tone, in.noiseTap, in.noiseShift);
        const fx::Acc dist = dist_[size_t(ch)].process(sum);
        const fx::Acc x = clickInsert(dist, in.click);
        yNew[size_t(ch)] = eq_[size_t(ch)].process(x);
        if (taps)
        {
            taps->input[size_t(ch)] = fx::add(in.tone, fx::shr(fx::Acc(in.noiseTap) * 65536, in.noiseShift));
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

    // The click update of this frame; its output enters the tail in the next frame.
    for (int ch = 0; ch < kNumChannels; ++ch)
        click_[size_t(ch)].process(lastWord_[size_t(ch)]);

    // 4. Counters. The global counter drives the output smoothers; the channel task groups run
    //    now in reference mode and at the start of the next frame in normal mode.
    ++counter_;
    ++frames_;
    if ((counter_ & 3) == 2)
        output_.tickSmoothers();
    for (auto& n : chCounter_)
        ++n;
    if (reference_)
        boundaryReference();
}
} // namespace syd
