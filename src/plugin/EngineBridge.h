// The plugin's only door into syd::Engine.
//
// The engine is still being built (PLAN phase 3). This bridge calls every engine function the
// plugin needs; a function the engine does not have yet is detected at compile time and becomes
// a no-op (or a small stand-in, noted below), so the plugin builds and runs at every stage of the
// core. Once the engine has them all, missingEngineFunctions() is empty and the stand-ins are
// dead code that can be removed.
//
// The bridge also remembers every setting it was given, so reset() can build a fresh engine and
// bring it back to the same state. Plain C++, no JUCE. Not thread-safe: the audio thread owns it.
#pragma once

#include "Engine.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace syd
{
class EngineBridge
{
public:
    EngineBridge();
    ~EngineBridge();

    // A fresh engine with every setting re-applied. Allocates: call it from prepareToPlay.
    void reset();

    // Kit and global parameters.
    void setParam(int ch, Param p, int value);
    void setMasterLevel(int value);
    void setIndependentNoise(bool on);
    void setEchoSync(bool on);
    void setEchoTempo(int stored);
    void setEchoDivision(int division);
    void setHostTempo(double bpm, bool valid);

    // Channel strip and routing.
    void setMute(int ch, bool on);
    void setSolo(int ch, bool on);
    void setOutput(int ch, int bus);
    void setBusEnabled(int bus, bool on);

    // MIDI setup (voice.md section 2).
    void setMidiChannel(int channel); // 0 = omni, 1..16
    void setMidiNote(int ch, int note);
    void setVelocityCurve(int ch, int curve);
    void setChromatic(int ch, bool on);
    void setChromaticChannel(int ch, int midiChannel); // 1..16

    // Triggers. noteOnNote goes through the note map and chromatic mode; noteOn triggers a
    // channel directly (audition, Syd Drums Single).
    void noteOn(int ch, int velocity);
    void noteOnNote(int midiNote, int velocity, int midiChannel);

    // Selects every pending wave at once (Engine::finishWaveSwitches), for a fresh engine that
    // has nothing sounding to fade out.
    void finishWaveSwitches();

    void renderFrame(FrameOutput& out);
    void renderFrame(FrameOutput& out, FrameTaps& taps); // also the per-channel taps, for the meters
    uint32_t hitCount(int ch) const;
    // True while echo repeats are still due (the preview keeps rendering until they have played).
    bool echoPending() const;

    // Names of the engine functions this bridge still stands in for.
    static std::vector<std::string> missingEngineFunctions();

private:
    struct Settings
    {
        std::array<ChannelParams, kNumChannels> params {};
        int masterLevel = 127;
        bool independentNoise = false;
        bool echoSync = true;
        int echoTempo = 90;
        int echoDivision = 2;
        double hostBpm = 120.0;
        bool hostTempoValid = false;
        std::array<bool, kNumChannels> mute {}, solo {};
        std::array<int, kNumChannels> output {};
        std::array<bool, kNumBuses> busEnabled {};
        int midiChannel = 0;
        std::array<int, kNumChannels> midiNote { 36, 37, 38, 39, 40, 41 };
        std::array<int, kNumChannels> velocityCurve {};
        std::array<bool, kNumChannels> chromatic {};
        std::array<int, kNumChannels> chromaticChannel { 1, 2, 3, 4, 5, 6 };
    };

    void applyAll();

    std::unique_ptr<Engine> engine_;
    Settings s_;
    std::array<uint32_t, kNumChannels> hits_ {}; // stand-in for Engine::hitCount
};
} // namespace syd
