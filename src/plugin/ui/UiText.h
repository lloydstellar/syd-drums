// Interface text that is not in ParamSpec: labels that follow the wave (tone-common.md 12), full
// names of list values for tooltips and the read-out (parameters.md 4), wave families.
#pragma once

#include <juce_core/juce_core.h>

namespace uitext
{
// Wave index (host list order, 0..39).
juce::String waveCode(int wave);     // "A3"
juce::String waveName(int wave);     // "SAW"
juce::String waveFamily(int wave);   // "Analog", "FM", ...

// Labels of the tone controls whose meaning follows the wave (tone-common.md 12); the control's
// own label for the others. target: syd::Param as int.
juce::String toneLabel(int target, int wave);
// false for a control the wave doesn't use (A1: Spectra, Timbre, Timbre Env, Timbre Decay).
bool toneUsed(int target, int wave);

// The value as shown on a control: ParamSpec's text, with list values written out where it
// helps ("LEVEL 1", "N2 · NOISE 2", "CLAP 3").
juce::String shortValue(int target, int value, const juce::String& specText);
// Full text for tooltips and the read-out: "Band-pass 12 dB", "A3 Saw", "Clap 3".
juce::String fullValue(int target, int value, const juce::String& specText);

juce::String noteName(int midiNote); // Ableton octaves, 36 = C1
} // namespace uitext
