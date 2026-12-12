// A kit preset: what a kit stores and loads (docs/spec/parameters.md 3 and 5.1): the 33 stored
// sound parameters of each channel (Mute Group included, the retired echo_bpm left out), the
// velocity curve of each channel and the global Echo Tempo. Master Level, Echo Sync and Division,
// mute, solo, outputs and the MIDI setup are the user's setup and not part of a kit.
#pragma once

#include "Params.h"
#include "Program.h"

#include <juce_core/juce_core.h>

#include <array>
#include <optional>

struct Kit
{
    static inline const juce::String kInitName { "INIT" };

    juce::String name { kInitName };
    std::array<syd::ChannelParams, syd::kNumChannels> channels {};
    std::array<int, syd::kNumChannels> velocityCurve {};
    int echoTempo = 90;

    // An imported program: channel 1's echo_bpm becomes the Echo Tempo, velocity curves LIN.
    static Kit fromProgram(const syd::Program& program, const juce::String& name);

    // JSON form: { "name", "echo_tempo", "channels": [ { "<key>": value, ..., "velocity_curve" } x6 ] }
    // with the parameter keys of parameters.md 5.2. Tone Wave is stored as its host list index.
    juce::var toVar() const;
    static std::optional<Kit> fromVar(const juce::var& v);

    // One channel in that JSON form, also used by channel presets. channelFromVar starts from
    // the INIT values and clamps; keys that are missing keep their INIT value.
    static juce::var channelToVar(const syd::ChannelParams& params, int velocityCurve);
    static void channelFromVar(const juce::var& v, syd::ChannelParams& params, int& velocityCurve);

    bool operator==(const Kit& other) const;
};
