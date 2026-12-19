// A kit preset: what a kit stores and loads (docs/spec/parameters.md 3 and 5.1): the 33 stored
// sound parameters of each channel (Mute Group included, the retired echo_bpm left out), the
// velocity curve and name of each channel, the global Echo Tempo and the four master effects
// (decision 24: stored with every kit, loaded only while KEEP MASTER FX is off). Master Level, Echo
// Sync and Division, mute, solo, outputs and the MIDI setup are the user's setup and not part of a kit.
#pragma once

#include "Params.h"
#include "Program.h"

#include <juce_core/juce_core.h>

#include <array>
#include <optional>

struct Kit
{
    static inline const juce::String kInitName { "INIT" };
    static constexpr int kMaxChannelName = 16;

    // A channel name as stored (decision 19): as typed, trimmed, control characters removed, at
    // most 16 characters. Shown in capitals. Empty: no name (the interface shows the wave).
    static juce::String cleanChannelName(const juce::String& name);

    juce::String name { kInitName };
    std::array<syd::ChannelParams, syd::kNumChannels> channels {};
    std::array<int, syd::kNumChannels> velocityCurve {};
    std::array<juce::String, syd::kNumChannels> channelNames {};
    int echoTempo = 90;
    // Master Compressor, Drive, Crunch and Transients as host values, in the order of
    // syd::host::masterParams(). A kit stored without them (the built-in banks, USER kits from
    // before 0.11.0) has them all OFF.
    using MasterFx = std::array<int, 4>;
    static MasterFx masterFxOff();
    MasterFx masterFx = masterFxOff();

    // An imported program: channel 1's echo_bpm becomes the Echo Tempo, velocity curves LIN,
    // no channel names (the format has none).
    static Kit fromProgram(const syd::Program& program, const juce::String& name);

    // JSON form: { "name", "echo_tempo", "master_compressor", ..., "master_transients",
    // "channels": [ { "name", "<key>": value, ..., "velocity_curve" } x6 ] } with the parameter keys
    // of parameters.md 5.2. Tone Wave is stored as its host list index.
    // A channel's "name" is left out when it is empty; files without it load with empty names.
    juce::var toVar() const;
    static std::optional<Kit> fromVar(const juce::var& v);

    // One channel in that JSON form, also used by channel presets. channelFromVar starts from
    // the INIT values and clamps; keys that are missing keep their INIT value.
    static juce::var channelToVar(const syd::ChannelParams& params, int velocityCurve, const juce::String& name);
    static void channelFromVar(const juce::var& v, syd::ChannelParams& params, int& velocityCurve, juce::String& name);
    // The master effects under their host keys in an object (missing keys: OFF), also used by the
    // USER sounds of Syd Drums Single.
    static void masterFxToVar(const MasterFx& fx, juce::DynamicObject& o);
    static MasterFx masterFxFromVar(const juce::var& v);

    bool operator==(const Kit& other) const;
};
