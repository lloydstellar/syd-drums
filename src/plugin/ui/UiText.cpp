#include "UiText.h"

#include "ParamSpec.h"
#include "Theme.h"

namespace uitext
{
namespace
{
using P = syd::Param;


// 0..39 in host list order: A1..A6, r1, r2, t1, F1..F6, H1..H7, P1..P4, d1..d9, C1, C2, C3, d10, d11
enum Family { kSine, kAnalog, kPulse, kRing, kTBridge, kFm, kFmSpread, kH1, kHarmonic, kTuned, kCymbal };

Family family(int w)
{
    if (w == 0) return kSine;
    if (w <= 4) return kAnalog;
    if (w == 5) return kPulse;
    if (w <= 7) return kRing;
    if (w == 8) return kTBridge;
    if (w == 12) return kFmSpread; // F4
    if (w <= 14) return kFm;
    if (w == 15) return kH1;
    if (w <= 21) return kHarmonic;
    if (w == 35 || w == 36) return kCymbal;
    if (w == 37) return kFm; // C3 (FM)
    return kTuned;           // P1..P4, d1..d11
}
} // namespace

juce::String waveCode(int wave)
{
    const auto& names = syd::host::listNames(int(P::ToneWave));
    if (wave < 0 || wave >= int(names.size()))
        return "?";
    const juce::String s(names[size_t(wave)]);
    return s.upToFirstOccurrenceOf(" ", false, false);
}

juce::String waveName(int wave)
{
    const auto& names = syd::host::listNames(int(P::ToneWave));
    if (wave < 0 || wave >= int(names.size()))
        return {};
    return juce::String(names[size_t(wave)]).fromFirstOccurrenceOf(" ", false, false).toUpperCase();
}

juce::String waveFamily(int wave)
{
    if (wave <= 5) return "Analog";
    if (wave <= 8) return "Ring and T-bridge";
    if (wave <= 14) return "FM";
    if (wave <= 21) return "Harmonic";
    if (wave <= 25) return "Tuned percussion";
    if (wave <= 34) return "Drum head";
    if (wave <= 37) return "Cymbal";
    return "Drum head (extra)";
}

juce::String toneLabel(int target, int wave)
{
    const auto f = family(wave);
    const bool spectra = target == int(P::ToneSpectra), timbre = target == int(P::ToneTimbre);
    const bool env = target == int(P::ToneTimbEnv), dec = target == int(P::ToneTimbDec);
    if (!(spectra || timbre || env || dec))
        return {};
    switch (f)
    {
    case kSine: return spectra ? "SPECTRA" : timbre ? "TIMBRE" : env ? "TIMBRE ENV" : "TIMBRE DECAY";
    case kAnalog:
    case kPulse:
    case kRing:
    case kCymbal:
        if (spectra)
            return f == kAnalog ? "DETUNE" : f == kPulse ? "PULSE WIDTH" : f == kRing ? "MOD PITCH" : "RESONANCE";
        return timbre ? "FILTER" : env ? "FILTER ENV" : "FILTER DECAY";
    case kTBridge: return spectra ? "OSC 2 PITCH" : timbre ? "OSC MIX" : env ? "MIX VELOCITY" : "OSC 2 DECAY";
    case kFm:
    case kFmSpread:
        if (spectra)
            return f == kFm ? "FM RATIO" : "SPREAD";
        return timbre ? "FM AMOUNT" : env ? "FM ENV" : "FM DECAY";
    case kH1:
    case kHarmonic:
    case kTuned:
        if (spectra)
            return f == kH1 ? "PARTIAL PITCH" : f == kHarmonic ? "STRETCH" : "OVERTONE TUNE";
        return timbre ? "PARTIALS" : env ? "BRIGHTNESS" : "UPPER DECAY";
    }
    return {};
}

bool toneUsed(int target, int wave)
{
    if (family(wave) != kSine)
        return true;
    return !(target == int(P::ToneSpectra) || target == int(P::ToneTimbre) || target == int(P::ToneTimbEnv)
             || target == int(P::ToneTimbDec));
}

juce::String shortValue(int target, int value, const juce::String& specText)
{
    switch (target)
    {
    case int(P::TonePunch):
    {
        static const char* const n[] = { "OFF", "LEVEL 1", "LEVEL 2", "LEVEL 3", "OCTAVE UP", "OCTAVE DOWN" };
        return value >= 0 && value < 6 ? juce::String(n[value]) : specText;
    }
    case int(P::ClickType):
    {
        static const char* const n[] = { "NOISE", "PULSE", "PULSE HP", "CHIRP" };
        return specText + " " + ui::kDot + " " + n[juce::jlimit(0, 3, value / 9)] + " " + juce::String(value % 9 + 1);
    }
    case int(P::NoiseAtkMode):
        if (value >= 4)
            return "CLAP " + juce::String(value - 3);
        return value == 0 ? juce::String("AD") : "LFO " + juce::String(value);
    default: return specText;
    }
}

juce::String fullValue(int target, int value, const juce::String& specText)
{
    switch (target)
    {
    case int(P::NoiseFilterType):
    {
        static const char* const n[] = { "Low-pass 12 dB", "Low-pass 24 dB", "Band-pass 6 dB", "Band-pass 12 dB",
                                         "High-pass 12 dB", "High-pass 24 dB", "High-pass 24 dB with high cut" };
        return value >= 0 && value < 7 ? juce::String(n[value]) : specText;
    }
    case int(P::NoiseAtkMode):
    {
        static const char* const n[] = { "Attack-decay", "LFO saw down", "LFO saw up", "LFO triangle" };
        return value < 4 ? juce::String(n[juce::jmax(0, value)]) : "Clap " + juce::String(value - 3);
    }
    case int(P::ToneDecayType):
    case int(P::NoiseDecayType):
    {
        static const char* const n[] = { "Exponential", "Linear", "Gate" };
        return value >= 0 && value < 3 ? juce::String(n[value]) : specText;
    }
    case int(P::DistType):
    {
        static const char* const n[] = { "Drive", "Sample and hold", "Ring modulator" };
        return value >= 0 && value < 3 ? juce::String(n[value]) : specText;
    }
    case int(P::TonePunch):
    {
        static const char* const n[] = { "Off", "Level 1", "Level 2", "Level 3", "Octave up", "Octave down" };
        return value >= 0 && value < 6 ? juce::String(n[value]) : specText;
    }
    case int(P::ClickType):
    {
        static const char* const n[] = { "Noise", "Pulse", "Pulse HP", "Chirp" };
        return specText + " " + n[juce::jlimit(0, 3, value / 9)] + " " + juce::String(value % 9 + 1);
    }
    default: return specText;
    }
}

juce::String noteName(int note)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    note = juce::jlimit(0, 127, note);
    return juce::String(names[note % 12]) + juce::String(note / 12 - 2);
}
} // namespace uitext
