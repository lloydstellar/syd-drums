#include "ParamSpec.h"

#include "Fixed.h"
#include "Tables.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace syd::host
{
namespace
{
constexpr double kF2 = kFs / 2.0; // tick rate of the noise envelope

ParamDef stored(Param p, std::string_view name, std::string_view label, bool list = false)
{
    const auto& info = paramInfo(p);
    return { int(p), info.slot, info.key, name, label, info.maxValue, info.defaultValue, list };
}

std::vector<std::string> numbered(const char* prefix, int count)
{
    std::vector<std::string> v;
    for (int i = 1; i <= count; ++i)
        v.push_back(prefix + std::to_string(i));
    return v;
}

std::vector<std::string> concat(std::initializer_list<std::vector<std::string>> parts)
{
    std::vector<std::string> v;
    for (const auto& p : parts)
        v.insert(v.end(), p.begin(), p.end());
    return v;
}

std::string fmt(const char* f, double a)
{
    char buf[64];
    std::snprintf(buf, sizeof buf, f, a);
    return buf;
}

std::string number(int v) { return std::to_string(v); }

std::string signedNumber(int v) { return v > 0 ? "+" + std::to_string(v) : std::to_string(v); }

std::string normalise(std::string_view s)
{
    std::string out;
    for (char c : s)
        if (!std::isspace(static_cast<unsigned char>(c)) && c != '+')
            out += char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string pitchText(int v)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int note = v / 2;
    std::string s = std::string(names[note % 12]) + std::to_string(note / 12 - 2); // 60 = C3
    if (v & 1)
        s += "+50c";
    const double hz = 440.0 * std::pow(2.0, (v / 2.0 - 69.0) / 12.0);
    return s + " " + (hz < 1000.0 ? fmt("%.1f Hz", hz) : formatHz(hz));
}

std::string levelText(int v, int top)
{
    if (v == 0)
        return "OFF";
    return number(v) + " (" + fmt("%.1f dB", 40.0 * std::log10(double(v) / top)) + ")";
}
} // namespace

const std::array<ParamDef, 35>& channelParams()
{
    static const std::array<ParamDef, 35> defs {
        // quick page (section 6)
        stored(Param::TonePitch, "Tone Pitch", "PITCH"),
        stored(Param::ToneBend, "Tone Bend", "BEND"),
        stored(Param::ToneDecay, "Tone Decay", "DECAY"),
        stored(Param::Mix, "Mix", "MIX"),
        stored(Param::NoiseFilterFreq, "Noise Filter Freq", "FREQ"),
        stored(Param::NoiseDecay, "Noise Decay", "DECAY"),
        stored(Param::ClickLevel, "Click Level", "LEVEL"),
        stored(Param::DistAmount, "Dist Amount", "AMOUNT"),
        // the rest of TONE
        stored(Param::ToneWave, "Tone Wave", "WAVE", true),
        stored(Param::ToneSpectra, "Tone Spectra", "SPECTRA"),
        stored(Param::ToneTimbre, "Tone Timbre", "TIMBRE"),
        stored(Param::ToneTimbEnv, "Tone Timbre Env", "TIMBRE ENV"),
        stored(Param::ToneTimbDec, "Tone Timbre Decay", "TIMBRE DECAY"),
        stored(Param::TonePunch, "Tone Punch", "PUNCH", true),
        stored(Param::ToneDecayType, "Tone Decay Type", "DECAY TYPE", true),
        stored(Param::ToneDecLo, "Tone Dec Lo", "DEC LO"),
        stored(Param::ToneBendTime, "Tone Bend Time", "BEND TIME"),
        // NOISE
        stored(Param::NoiseFilterType, "Noise Filter Type", "FILTER", true),
        stored(Param::NoiseFilterRes, "Noise Filter Res", "RES"),
        stored(Param::NoiseFilterEnv, "Noise Filter Env", "FILTER ENV"),
        stored(Param::NoiseAtkMode, "Noise Env Mode", "MODE", true),
        stored(Param::NoiseAttack, "Noise Attack", "ATTACK"),
        stored(Param::NoiseDecayType, "Noise Decay Type", "DECAY TYPE", true),
        stored(Param::NoiseDecLo, "Noise Dec Lo", "DEC LO"),
        // CLICK, DIST, EQ
        stored(Param::ClickType, "Click Type", "TYPE", true),
        stored(Param::DistType, "Dist Type", "TYPE", true),
        stored(Param::EqFreq, "EQ Freq", "FREQ"),
        stored(Param::EqGain, "EQ Gain", "GAIN"),
        // ECHO
        stored(Param::EchoFeedback, "Echo Feedback", "FEEDBACK"),
        stored(Param::EchoAmount, "Echo Amount", "AMOUNT"),
        // OUTPUT
        stored(Param::Level, "Level", "LEVEL"),
        stored(Param::Pan, "Pan", "PAN"),
        stored(Param::MuteGroup, "Mute Group", "MUTE GROUP", true),
        ParamDef { kMute, 93, "mute", "Mute", "MUTE", 1, 0, true },
        ParamDef { kSolo, 94, "solo", "Solo", "SOLO", 1, 0, true },
    };
    return defs;
}

const std::array<ParamDef, 5>& globalParams()
{
    static const std::array<ParamDef, 5> defs { {
        { kMasterLevel, 1, "master_level", "Master Level", "MASTER", 127, 127, false },
        { kIndependentNoise, 2, "noise_independent", "Independent Noise", "INDEPENDENT NOISE", 1, 0, true },
        { kEchoSync, 3, "echo_sync", "Echo Sync", "SYNC", 1, 1, true },
        { kEchoTempo, 4, "echo_tempo", "Echo Tempo", "TEMPO", 570, 90, false },
        { kEchoDivision, 5, "echo_division", "Echo Division", "DIVISION", 10, 2, true },
    } };
    return defs;
}

const std::array<ParamDef, 4>& masterParams()
{
    static const std::array<ParamDef, 4> defs { {
        { kMasterCompressor, 6, "master_compressor", "Master Compressor", "COMPRESSOR", 100, 0, false, 2 },
        { kMasterDrive, 7, "master_drive", "Master Drive", "DRIVE", 100, 0, false, 2 },
        { kMasterCrunch, 8, "master_crunch", "Master Crunch", "CRUNCH", 100, 0, false, 2 },
        { kMasterTransients, 9, "master_transients", "Master Transients", "TRANSIENTS", 200, 100, false, 2 },
    } };
    return defs;
}

const std::vector<std::string>& listNames(int target)
{
    static const std::vector<std::string> none;
    static const std::vector<std::string> offOn { "OFF", "ON" };
    static const std::vector<std::string> waves {
        "A1 Sine", "A2 Triangle", "A3 Saw", "A4 Square", "A5 HP square", "A6 Pulse", "r1 Ring 1", "r2 Ring 2",
        "t1 T-bridge", "F1 FM 1", "F2 FM 2", "F3 FM 3", "F4 FM 4", "F5 FM 5", "F6 FM 6", "H1 Harmonic 1",
        "H2 Harmonic 2", "H3 Harmonic 3", "H4 Harmonic 4", "H5 Harmonic 5", "H6 Harmonic 6", "H7 Harmonic 7",
        "P1 Tuned perc 1", "P2 Tuned perc 2", "P3 Tuned perc 3", "P4 Tuned perc 4", "d1 Drum head 1",
        "d2 Drum head 2", "d3 Drum head 3", "d4 Drum head 4", "d5 Drum head 5", "d6 Drum head 6", "d7 Drum head 7",
        "d8 Drum head 8", "d9 Drum head 9", "C1 Cymbal 1", "C2 Cymbal 2", "C3 Cymbal 3 (FM)", "d10 Drum head 10",
        "d11 Drum head 11",
    };
    static const std::vector<std::string> punch { "OFF", "L1", "L2", "L3", "UP", "DOWN" };
    static const std::vector<std::string> toneDecayType { "EXP", "LIN" };
    static const std::vector<std::string> filter { "LP12", "LP24", "BP6", "BP12", "HP12", "HP24", "HPHC" };
    static const std::vector<std::string> mode = concat({ { "AD", "LFO1", "LFO2", "LFO3" }, numbered("CLP", 9) });
    static const std::vector<std::string> noiseDecayType { "EXP", "LIN", "GATE" };
    static const std::vector<std::string> click =
        concat({ numbered("N", 9), numbered("P", 9), numbered("PH", 9), numbered("C", 9) });
    static const std::vector<std::string> dist { "DRIVE", "S&H", "RING" };
    static const std::vector<std::string> division { "1/2", "1/4 D", "1/4", "1/4 T", "1/8 D", "1/8",
                                                     "1/8 T", "1/16 D", "1/16", "1/16 T", "1/32" };
    switch (target)
    {
    case int(Param::ToneWave): return waves;
    case int(Param::TonePunch): return punch;
    case int(Param::ToneDecayType): return toneDecayType;
    case int(Param::NoiseFilterType): return filter;
    case int(Param::NoiseAtkMode): return mode;
    case int(Param::NoiseDecayType): return noiseDecayType;
    case int(Param::ClickType): return click;
    case int(Param::DistType): return dist;
    case int(Param::MuteGroup):
    case kMute:
    case kSolo:
    case kIndependentNoise:
    case kEchoSync: return offOn;
    case kEchoDivision: return division;
    default: return none;
    }
}

std::string formatTime(double s)
{
    if (s < 0.001)
        return fmt("%.2f ms", s * 1000.0);
    if (s < 0.01)
        return fmt("%.1f ms", s * 1000.0);
    if (s < 1.0)
        return fmt("%.0f ms", s * 1000.0);
    return fmt("%.2f s", s);
}

std::string formatHz(double hz)
{
    if (hz < 100.0)
        return fmt("%.1f Hz", hz);
    if (hz < 1000.0)
        return fmt("%.0f Hz", hz);
    if (hz < 10000.0)
        return fmt("%.2f kHz", hz / 1000.0);
    return fmt("%.1f kHz", hz / 1000.0);
}

double noiseDecaySeconds(int d) { return (38.0859375 + 673.91886 * (std::pow(1.1146037952, d) - 1.0)) / kF2; }

double noiseAttackSeconds(int a)
{
    const double ticks = a == 0 ? 2147483648.0 / 980612377.0 : 4.7607421875 + 384.65847 * (std::pow(1.096478190142, a) - 1.0);
    return ticks / kF2;
}

double lfoRateHz(int a) { return 15.0 + 185.0 * (std::pow(1.05, a) - 1.0) / (std::pow(1.05, 50) - 1.0); }

double bendTimeSeconds(int t)
{
    const double k = std::nearbyint(1654.93 - 32.771 * t + 24876.17 * std::pow(0.831761, t));
    return -32.0 / (kFs * std::log(1.0 - k / 65536.0));
}

double filterCutoffHz(int freq, int type)
{
    static const int scale[] = { 32767, 32113, 32767, 32767, 32113, 31457, 32767 };
    static const int offset[] = { 0, 655, 0, 0, 0, 0, 0 };
    type = std::clamp(type, 0, 6);
    const int base = freq >= 50 ? 32767 : 655 * std::max(0, freq);
    const int s = fx::rs(fx::Acc(base) * 65536); // envelope term 0
    int cw = fx::qmul(s, scale[type]) + offset[type];
    cw = std::clamp(cw, 0, 32767);
    const int i = std::min(cw >> 6, 511);
    return 50.0 + (17050.0 / 63.0) * (std::pow(64.0, i / 511.0) - 1.0);
}

double filterQ(int res)
{
    const int g20 = res <= 0 ? 32767 : 1638 * (20 - std::min(res, 20));
    const int r = fx::qmul(g20, 29184) + 3584;
    return 1.0 / (2.0 * r / 32768.0);
}

double eqCentreHz(int f) { return 187.358977 * std::pow(1.0867358333, f) - 137.953441; }

double echoBpm(int r)
{
    if (r <= 470)
        return r + 30;
    if (r <= 520)
        return 2 * r - 440;
    if (r <= 540)
        return 5 * r - 2000;
    return 10 * r - 4700;
}

std::string displayText(int target, int v, const DisplayContext& ctx)
{
    const auto& names = listNames(target);
    if (!names.empty())
        return v >= 0 && v < int(names.size()) ? names[size_t(v)] : number(v);

    switch (target)
    {
    case int(Param::TonePitch): return pitchText(v);
    case int(Param::ToneBend):
    case int(Param::NoiseFilterEnv): return signedNumber(v - 50);
    case int(Param::ToneDecay):
    case int(Param::NoiseDecay): return formatTime(noiseDecaySeconds(v));
    case int(Param::ToneDecLo):
    case int(Param::NoiseDecLo): return v == 0 ? "OFF" : formatTime(noiseDecaySeconds(v - 1));
    case int(Param::ToneBendTime): return formatTime(bendTimeSeconds(v));
    case int(Param::Mix): return "T " + number(std::min(v, 20)) + " / N " + number(std::min(40 - v, 20));
    case int(Param::NoiseFilterFreq): return formatHz(filterCutoffHz(v, ctx.filterType));
    case int(Param::NoiseFilterRes): return number(v) + " (Q " + fmt("%.2f", filterQ(v)) + ")";
    case int(Param::NoiseAttack):
        return ctx.noiseMode == 0 ? formatTime(noiseAttackSeconds(v)) : formatHz(lfoRateHz(v));
    case int(Param::ClickLevel):
    case int(Param::EchoAmount): return v == 0 ? "OFF" : number(v);
    case int(Param::DistAmount):
    {
        if (v <= 0)
            return "OFF";
        const auto& t = Tables::get();
        const int a = std::min(v, 50);
        if (ctx.distType == int(DistType::SampleHold))
            return number(v) + " (" + formatHz(kFs * t.holdRate[size_t(a)] / 65536.0) + ")";
        if (ctx.distType == int(DistType::Ring))
            return number(v) + " (" + formatHz(kFs * t.ringInc[size_t(a)] / 65536.0) + ")";
        return number(v);
    }
    case int(Param::EqFreq): return formatHz(eqCentreHz(v));
    case int(Param::EqGain): return (v == 24 ? std::string("0") : signedNumber(v - 24)) + " dB";
    case int(Param::EchoFeedback): return v <= 20 ? number(v) : "REP " + number(v - 20);
    case int(Param::Level): return levelText(v, 50);
    case int(Param::Pan): return v < 20 ? "L" + number(20 - v) : v == 20 ? "C" : "R" + number(v - 20);
    case kMasterLevel: return levelText(v, 127);
    case kEchoTempo: return fmt("%.0f BPM", echoBpm(v));
    case kMasterCompressor:
    case kMasterDrive:
    case kMasterCrunch: return v <= 0 ? "OFF" : number(v) + "%";
    case kMasterTransients: return v == 100 ? "OFF" : signedNumber(v - 100) + "%";
    default: return number(v); // Spectra, Timbre, Timbre Env, Timbre Decay
    }
}

int valueFromText(int target, int maxValue, std::string_view text, const DisplayContext& ctx)
{
    const std::string want = normalise(text);
    for (int v = 0; v <= maxValue; ++v)
        if (normalise(displayText(target, v, ctx)) == want)
            return v;
    // the first word only, so "C3" finds "C3 261.6 Hz" and "35" finds "35 (-6.0 dB)"
    for (int v = 0; v <= maxValue; ++v)
    {
        const std::string d = displayText(target, v, ctx);
        if (normalise(d.substr(0, d.find(' '))) == want)
            return v;
    }
    const std::string s(text);
    char* end = nullptr;
    const long n = std::strtol(s.c_str(), &end, 10);
    if (end == s.c_str())
        return target == kMasterTransients ? 100 : 0;
    if (target == kMasterTransients) // typed as shown: -100 .. +100
        return int(std::clamp<long>(n + 100, 0, maxValue));
    return int(std::clamp<long>(n, 0, maxValue));
}
} // namespace syd::host
