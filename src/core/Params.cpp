#include "Params.h"

namespace syd
{
namespace
{
// Key, slot, bit offset / width, maximum, default (parameters.md sections 3 and 7.3).
// The default of ToneWave is the host index of d1 (wave code 7).
constexpr std::array<ParamInfo, kNumStoredParams> kTable { {
    { Param::NoiseFilterType, "noise_filter_type", 30, 2, 3, 6, 0 },
    { Param::NoiseFilterFreq, "noise_filter_freq", 31, 5, 6, 50, 25 },
    { Param::NoiseFilterRes, "noise_filter_res", 32, 11, 5, 20, 0 },
    { Param::NoiseAttack, "noise_attack", 35, 22, 6, 50, 0 },
    { Param::NoiseAtkMode, "noise_atk_mode", 34, 30, 4, 12, 0 },
    { Param::NoiseDecayType, "noise_decay_type", 37, 34, 2, 2, 0 },
    { Param::NoiseDecay, "noise_decay", 36, 36, 6, 50, 25 },
    { Param::NoiseDecLo, "noise_dec_lo", 38, 42, 6, 51, 0 },
    { Param::DistAmount, "dist_amount", 60, 48, 6, 50, 0 },
    { Param::DistType, "dist_type", 61, 57, 2, 2, 0 },
    { Param::EqGain, "eq_gain", 71, 59, 6, 48, 24 },
    { Param::EqFreq, "eq_freq", 70, 65, 6, 50, 25 },
    { Param::EchoBpm, "echo_bpm", -1, 71, 10, 570, 90 },
    { Param::EchoFeedback, "echo_feedback", 80, 81, 5, 29, 0 },
    { Param::EchoAmount, "echo_amount", 81, 86, 5, 20, 0 },
    { Param::Level, "level", 90, 91, 6, 50, 50 },
    { Param::ToneWave, "tone_wave", 0, 102, 6, 39, 26 },
    { Param::ToneSpectra, "tone_spectra", 1, 108, 7, 99, 50 },
    { Param::ToneTimbEnv, "tone_timb_env", 3, 115, 6, 50, 25 },
    { Param::ToneTimbre, "tone_timbre", 2, 121, 6, 50, 0 },
    { Param::ToneTimbDec, "tone_timb_dec", 4, 127, 6, 50, 25 },
    { Param::TonePunch, "tone_punch", 5, 136, 3, 5, 0 },
    { Param::ToneDecayType, "tone_decay_type", 7, 139, 2, 1, 0 },
    { Param::ToneDecay, "tone_decay", 6, 141, 6, 50, 25 },
    { Param::ToneDecLo, "tone_dec_lo", 8, 147, 6, 51, 0 },
    { Param::TonePitch, "tone_pitch", 9, 153, 8, 255, 120 },
    { Param::ToneBend, "tone_bend", 10, 161, 7, 100, 50 },
    { Param::ToneBendTime, "tone_bend_time", 11, 168, 6, 50, 25 },
    { Param::ClickLevel, "click_level", 50, 174, 6, 50, 0 },
    { Param::ClickType, "click_type", 51, 180, 6, 35, 0 },
    { Param::Mix, "mix", 20, 186, 6, 40, 20 },
    { Param::MuteGroup, "mute_group", 92, 192, 1, 1, 0 },
    { Param::NoiseFilterEnv, "noise_filter_env", 33, 193, 7, 100, 50 },
    { Param::Pan, "pan", 91, 200, 6, 40, 20 },
} };

// Wave code per host list index (parameters.md D1, tone-common.md section 2).
constexpr std::array<int, 40> kWaveCodes { 23, 26, 24, 25, 36, 37, 38, 39, 35, 28, 29, 30, 31, 32,
                                           33, 0,  1,  2,  3,  4,  5,  6,  15, 16, 17, 18, 7,  8,
                                           9,  10, 11, 12, 13, 14, 27, 21, 22, 34, 19, 20 };
} // namespace

const std::array<ParamInfo, kNumStoredParams>& paramTable() { return kTable; }

const ParamInfo& paramInfo(Param p) { return kTable[size_t(p)]; }

std::optional<Param> paramByKey(std::string_view key)
{
    for (const auto& info : kTable)
        if (info.key == key)
            return info.id;
    return std::nullopt;
}

int waveCodeFromIndex(int index) { return index >= 0 && index < 40 ? kWaveCodes[size_t(index)] : -1; }

int waveIndexFromCode(int code)
{
    for (int i = 0; i < 40; ++i)
        if (kWaveCodes[size_t(i)] == code)
            return i;
    return -1;
}

ChannelParams::ChannelParams()
{
    for (const auto& info : kTable)
        v[size_t(info.id)] = info.defaultValue;
}
} // namespace syd
