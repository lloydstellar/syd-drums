#include "EngineBridge.h"

namespace syd
{
// Calls engine_->name(args...) when the engine has that function and returns true; otherwise
// does nothing and returns false. Decided at compile time.
#define SYD_ENGINE_CALL(name, ...)                                                                                     \
    [&](auto& e) {                                                                                                     \
        if constexpr (requires { e.name(__VA_ARGS__); })                                                               \
        {                                                                                                              \
            e.name(__VA_ARGS__);                                                                                       \
            return true;                                                                                               \
        }                                                                                                              \
        else                                                                                                           \
            return false;                                                                                              \
    }(*engine_)

namespace
{
template <class E>
std::vector<std::string> missingIn()
{
    std::vector<std::string> m;
    auto need = [&](bool has, const char* name)
    {
        if (!has)
            m.emplace_back(name);
    };
    need(requires(E& e) { e.noteOn(0, 0); }, "noteOn");
    need(requires(E& e) { e.noteOnNote(0, 0, 0); }, "noteOnNote");
    need(requires(E& e) { e.setParam(0, Param::Level, 0); }, "setParam");
    need(requires(E& e) { e.setMasterLevel(0); }, "setMasterLevel");
    need(requires(E& e) { e.setMute(0, true); }, "setMute");
    need(requires(E& e) { e.setSolo(0, true); }, "setSolo");
    need(requires(E& e) { e.setOutput(0, 0); }, "setOutput");
    need(requires(E& e) { e.setBusEnabled(0, true); }, "setBusEnabled");
    need(requires(E& e) { e.setIndependentNoise(true); }, "setIndependentNoise");
    need(requires(E& e) { e.setEchoSync(true); }, "setEchoSync");
    need(requires(E& e) { e.setEchoTempo(0); }, "setEchoTempo");
    need(requires(E& e) { e.setEchoDivision(0); }, "setEchoDivision");
    need(requires(E& e) { e.setHostTempo(120.0, true); }, "setHostTempo");
    need(requires(E& e) { e.setMidiChannel(0); }, "setMidiChannel");
    need(requires(E& e) { e.setMidiNote(0, 0); }, "setMidiNote");
    need(requires(E& e) { e.setVelocityCurve(0, 0); }, "setVelocityCurve");
    need(requires(E& e) { e.setChromatic(0, true); }, "setChromatic");
    need(requires(E& e) { e.setChromaticChannel(0, 1); }, "setChromaticChannel");
    need(requires(const E& e) { uint32_t(e.hitCount(0)); }, "hitCount");
    return m;
}

bool validChannel(int ch) { return ch >= 0 && ch < kNumChannels; }
} // namespace

EngineBridge::EngineBridge()
{
    s_.busEnabled.fill(true);
    reset();
}

EngineBridge::~EngineBridge() = default;

std::vector<std::string> EngineBridge::missingEngineFunctions() { return missingIn<Engine>(); }

void EngineBridge::reset()
{
    engine_ = std::make_unique<Engine>();
    hits_.fill(0);
    applyAll();
    finishWaveSwitches(); // nothing sounds yet: the waves of the settings are selected at once
}

void EngineBridge::finishWaveSwitches() { SYD_ENGINE_CALL(finishWaveSwitches); }

void EngineBridge::applyAll()
{
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        for (const auto& info : paramTable())
            SYD_ENGINE_CALL(setParam, ch, info.id, s_.params[size_t(ch)][info.id]);
        SYD_ENGINE_CALL(setMute, ch, s_.mute[size_t(ch)]);
        SYD_ENGINE_CALL(setSolo, ch, s_.solo[size_t(ch)]);
        SYD_ENGINE_CALL(setOutput, ch, s_.output[size_t(ch)]);
        SYD_ENGINE_CALL(setMidiNote, ch, s_.midiNote[size_t(ch)]);
        SYD_ENGINE_CALL(setVelocityCurve, ch, s_.velocityCurve[size_t(ch)]);
        SYD_ENGINE_CALL(setChromatic, ch, s_.chromatic[size_t(ch)]);
        SYD_ENGINE_CALL(setChromaticChannel, ch, s_.chromaticChannel[size_t(ch)]);
    }
    for (int b = 1; b < kNumBuses; ++b)
        SYD_ENGINE_CALL(setBusEnabled, b, s_.busEnabled[size_t(b)]);
    SYD_ENGINE_CALL(setMasterLevel, s_.masterLevel);
    SYD_ENGINE_CALL(setIndependentNoise, s_.independentNoise);
    SYD_ENGINE_CALL(setEchoSync, s_.echoSync);
    SYD_ENGINE_CALL(setEchoTempo, s_.echoTempo);
    SYD_ENGINE_CALL(setEchoDivision, s_.echoDivision);
    SYD_ENGINE_CALL(setHostTempo, s_.hostBpm, s_.hostTempoValid);
    SYD_ENGINE_CALL(setMidiChannel, s_.midiChannel);
}

bool EngineBridge::echoPending() const
{
    if constexpr (requires(const Engine& e) { e.echoList().records().empty(); })
        return !engine_->echoList().records().empty();
    else
        return false;
}

void EngineBridge::setParam(int ch, Param p, int value)
{
    if (!validChannel(ch))
        return;
    s_.params[size_t(ch)][p] = value;
    SYD_ENGINE_CALL(setParam, ch, p, value);
}

void EngineBridge::setMasterLevel(int value)
{
    s_.masterLevel = value;
    SYD_ENGINE_CALL(setMasterLevel, value);
}

void EngineBridge::setIndependentNoise(bool on)
{
    s_.independentNoise = on;
    SYD_ENGINE_CALL(setIndependentNoise, on);
}

void EngineBridge::setEchoSync(bool on)
{
    s_.echoSync = on;
    SYD_ENGINE_CALL(setEchoSync, on);
}

void EngineBridge::setEchoTempo(int stored)
{
    s_.echoTempo = stored;
    SYD_ENGINE_CALL(setEchoTempo, stored);
}

void EngineBridge::setEchoDivision(int division)
{
    s_.echoDivision = division;
    SYD_ENGINE_CALL(setEchoDivision, division);
}

void EngineBridge::setHostTempo(double bpm, bool valid)
{
    if (!(bpm < s_.hostBpm) && !(bpm > s_.hostBpm) && valid == s_.hostTempoValid)
        return; // unchanged
    s_.hostBpm = bpm;
    s_.hostTempoValid = valid;
    SYD_ENGINE_CALL(setHostTempo, bpm, valid);
}

void EngineBridge::setMute(int ch, bool on)
{
    if (!validChannel(ch))
        return;
    s_.mute[size_t(ch)] = on;
    SYD_ENGINE_CALL(setMute, ch, on);
}

void EngineBridge::setSolo(int ch, bool on)
{
    if (!validChannel(ch))
        return;
    s_.solo[size_t(ch)] = on;
    SYD_ENGINE_CALL(setSolo, ch, on);
}

void EngineBridge::setOutput(int ch, int bus)
{
    if (!validChannel(ch))
        return;
    s_.output[size_t(ch)] = bus;
    SYD_ENGINE_CALL(setOutput, ch, bus);
}

void EngineBridge::setBusEnabled(int bus, bool on)
{
    if (bus <= 0 || bus >= kNumBuses)
        return;
    s_.busEnabled[size_t(bus)] = on;
    SYD_ENGINE_CALL(setBusEnabled, bus, on);
}

void EngineBridge::setMidiChannel(int channel)
{
    s_.midiChannel = channel;
    SYD_ENGINE_CALL(setMidiChannel, channel);
}

void EngineBridge::setMidiNote(int ch, int note)
{
    if (!validChannel(ch))
        return;
    s_.midiNote[size_t(ch)] = note;
    SYD_ENGINE_CALL(setMidiNote, ch, note);
}

void EngineBridge::setVelocityCurve(int ch, int curve)
{
    if (!validChannel(ch))
        return;
    s_.velocityCurve[size_t(ch)] = curve;
    SYD_ENGINE_CALL(setVelocityCurve, ch, curve);
}

void EngineBridge::setChromatic(int ch, bool on)
{
    if (!validChannel(ch))
        return;
    s_.chromatic[size_t(ch)] = on;
    SYD_ENGINE_CALL(setChromatic, ch, on);
}

void EngineBridge::setChromaticChannel(int ch, int midiChannel)
{
    if (!validChannel(ch))
        return;
    s_.chromaticChannel[size_t(ch)] = midiChannel;
    SYD_ENGINE_CALL(setChromaticChannel, ch, midiChannel);
}

void EngineBridge::noteOn(int ch, int velocity)
{
    if (!validChannel(ch) || velocity <= 0)
        return;
    ++hits_[size_t(ch)];
    SYD_ENGINE_CALL(noteOn, ch, velocity);
}

void EngineBridge::noteOnNote(int midiNote, int velocity, int midiChannel)
{
    if (velocity <= 0)
        return; // a note-on with velocity 0 is a note-off, which is ignored
    if (SYD_ENGINE_CALL(noteOnNote, midiNote, velocity, midiChannel))
        return;

    // Stand-in for the engine's note map (voice.md 2 and 2.1), without the chromatic pitch
    // offset: chromatic channels take every note on their MIDI channel; a MIDI channel claimed by
    // a chromatic channel is not used by the note map.
    bool claimed = false;
    for (int ch = 0; ch < kNumChannels; ++ch)
        if (s_.chromatic[size_t(ch)] && s_.chromaticChannel[size_t(ch)] == midiChannel)
        {
            claimed = true;
            noteOn(ch, velocity);
        }
    if (claimed || (s_.midiChannel != 0 && s_.midiChannel != midiChannel))
        return;
    for (int ch = 0; ch < kNumChannels; ++ch)
        if (!s_.chromatic[size_t(ch)] && s_.midiNote[size_t(ch)] == midiNote)
            noteOn(ch, velocity);
}

void EngineBridge::renderFrame(FrameOutput& out) { engine_->renderFrame(out); }

void EngineBridge::renderFrame(FrameOutput& out, FrameTaps& taps) { engine_->renderFrame(out, nullptr, &taps); }

uint32_t EngineBridge::hitCount(int ch) const
{
    if (!validChannel(ch))
        return 0;
    return [&](const auto& e) -> uint32_t
    {
        if constexpr (requires { uint32_t(e.hitCount(0)); })
            return uint32_t(e.hitCount(ch));
        else
            return hits_[size_t(ch)];
    }(*engine_);
}

#undef SYD_ENGINE_CALL
} // namespace syd
