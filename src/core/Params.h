// Parameter inventory (docs/spec/parameters.md): the 34 stored channel parameters, their ranges,
// defaults and storage in a .nd2p channel record, plus the global parameters.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace syd
{
constexpr int kNumChannels = 6;

// Engine rate: 78 MHz / 2048 = 38,085.9375 Hz (spec README, "Sample rate and time").
constexpr double kFs = 78000000.0 / 2048.0;

// Stored channel parameters, in .nd2p record order (parameters.md 7.3). EchoBpm is the retired
// per-channel tempo field: kept so programs round-trip, never a host parameter.
enum class Param : int
{
    NoiseFilterType,
    NoiseFilterFreq,
    NoiseFilterRes,
    NoiseAttack,
    NoiseAtkMode,
    NoiseDecayType,
    NoiseDecay,
    NoiseDecLo,
    DistAmount,
    DistType,
    EqGain,
    EqFreq,
    EchoBpm,
    EchoFeedback,
    EchoAmount,
    Level,
    ToneWave,
    ToneSpectra,
    ToneTimbEnv,
    ToneTimbre,
    ToneTimbDec,
    TonePunch,
    ToneDecayType,
    ToneDecay,
    ToneDecLo,
    TonePitch,
    ToneBend,
    ToneBendTime,
    ClickLevel,
    ClickType,
    Mix,
    MuteGroup,
    NoiseFilterEnv,
    Pan,
    Count
};

constexpr int kNumStoredParams = int(Param::Count);

struct ParamInfo
{
    Param id;
    std::string_view key; // string ID suffix, c<channel>_<key> (parameters.md 5.2)
    int slot;             // host slot, -1 for the retired echo_bpm
    int bitOffset;        // position in the 224-bit channel record
    int bitWidth;
    int maxValue;         // stored range is 0..maxValue
    int defaultValue;
};

const std::array<ParamInfo, kNumStoredParams>& paramTable();
const ParamInfo& paramInfo(Param p);
std::optional<Param> paramByKey(std::string_view key);

// Distortion and filter type values used by the engine.
enum class DistType : int { Drive = 0, SampleHold = 1, Ring = 2 };
enum class FilterType : int { LP12 = 0, LP24, BP6, BP12, HP12, HP24, HPHC };

// Tone Wave: the host list index (0..39) and the wave code stored in a program (D1).
int waveCodeFromIndex(int index);
int waveIndexFromCode(int code); // -1 for an invalid code

// One channel's stored parameters. ToneWave holds the host list index, not the wave code.
struct ChannelParams
{
    std::array<int, kNumStoredParams> v {};

    ChannelParams(); // INIT values
    int operator[](Param p) const { return v[size_t(p)]; }
    int& operator[](Param p) { return v[size_t(p)]; }
};

// Per-channel settings that are plugin state, not kit parameters (parameters.md 3.8).
struct ChannelState
{
    bool mute = false;
    bool solo = false;
    int output = 0; // 0 = MAIN, 1..6 = OUT 1..OUT 6
};

// Global parameters (parameters.md 5.1).
struct GlobalParams
{
    int masterLevel = 127;
    bool independentNoise = false;
    bool echoSync = true;
    int echoTempo = 90;
    int echoDivision = 2;
    int midiChannel = 0; // note map channel: 0 = omni, 1..16 (plugin state, not a host parameter)
};
} // namespace syd
