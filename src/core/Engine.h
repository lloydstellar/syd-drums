// The six-channel engine at the native rate (docs/spec/README.md, "Render order per frame").
//
// Contents (PLAN phase 3, steps 1 to 4): the channel tail (mix words, distortion, click
// insertion, EQ), level/pan/master with smoothing, the output sum with clipping and the multi-out
// routing; the noise generator, noise envelope, VCA and noise filter; the click generator; voice
// start with velocity curves, the note map and chromatic mode; the echo scheduler and the mute
// group; the tone models of all 40 waves (Tone.h).
//
// The public contract for the plugin shell is listed in API.md next to this file.
#pragma once

#include "Click.h"
#include "Echo.h"
#include "Fixed.h"
#include "Noise.h"
#include "Output.h"
#include "Params.h"
#include "Program.h"
#include "Tail.h"
#include "Tone.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <vector>

namespace syd
{
// What the tail of one channel receives in one frame: the tone accumulator (Mix tone gain
// applied), the noise filter's output tap word and envelope exponent, and the click word of the
// previous frame.
struct TailInput
{
    fx::Acc tone = 0;
    int32_t noiseTap = 0;
    int32_t noiseShift = 0; // 0..16
    int32_t click = 0;
};

// Intermediate per-channel signals of one frame, for module tests.
struct FrameTaps
{
    std::array<fx::Acc, kNumChannels> input {}; // tone + noise before the division by 4, 40-bit
    std::array<fx::Acc, kNumChannels> sum {};  // tail sum (section 2), 40-bit
    std::array<fx::Acc, kNumChannels> dist {}; // distortion output, 40-bit
    std::array<fx::Acc, kNumChannels> tail {}; // EQ input X_c, 32-bit word
    std::array<fx::Acc, kNumChannels> eq {};   // EQ output Y_c, 32-bit word
};

// Output words of one frame: bus 0 = MAIN, 1..6 = OUT 1..OUT 6; [0] = left, [1] = right.
// Signed 32-bit, full scale = 2^31.
using FrameOutput = std::array<std::array<int32_t, 2>, kNumBuses>;

// Reference mode only: the phases of the original's control clocks relative to the frame grid
// (README "Reference mode", voice.md 4, echo.md 7). Times are in 1/256 frame from engine start.
// A tick at time T is handled at the first frame boundary B with 256 * B >= T, after that
// boundary's task groups and note starts.
struct RefClocks
{
    bool serialiseEvents = true; // note events one per 1/1250 s tick; false: straight to the slot
    int64_t eventPhase = 0;      // first 1250 Hz tick
    int64_t echoTickPhase = 0;   // first 749.9423 Hz tick (echo time base)
    int64_t echoPopPhase = 0;    // first 400 Hz tick (echo processing)
    // Wave clock (tone-common.md 2.1): it ticks on the first echo time-base tick whose count c
    // has c - waveDue > 0 (16-bit), then on every fourth one (waveDue = c + 3 each time).
    uint16_t waveDue = 3;

    static constexpr int64_t kEventPeriod = 7800;    // 30.46875 frames
    static constexpr int64_t kEchoTickPeriod = 13001; // 50.78515625 frames
    static constexpr int64_t kEchoPopPeriod = 24375;  // 95.21484375 frames
};

class Engine
{
public:
    explicit Engine(bool referenceMode = false);

    bool referenceMode() const { return reference_; }

    // ---- kit parameters
    void setParam(int ch, Param p, int value);
    int param(int ch, Param p) const { return params_[size_t(ch)][p]; }
    // All six channels; the echo tempo is not touched. In reference mode the waves are switched
    // at once, before the other parameters (as the reference renderer loads a program).
    void setProgram(const Program& program);
    // A new wave takes effect after the deferred switch of tone-common.md 2.1 (the old sound
    // gets a fast release first). This completes every pending switch now, as a program load
    // in the reference renderer does; tests and tools call it after setting up a kit.
    void finishWaveSwitches();
    void setMasterLevel(int value);
    int masterLevel() const { return global_.masterLevel; }

    // ---- global settings (parameters.md 5.1)
    void setIndependentNoise(bool on) { global_.independentNoise = on; }
    void setEchoSync(bool on) { global_.echoSync = on; }
    void setEchoTempo(int stored);   // 0..570
    void setEchoDivision(int index); // 0..10: 1/2, 1/4 D, 1/4, 1/4 T, 1/8 D, 1/8, 1/8 T, 1/16 D, 1/16, 1/16 T, 1/32
    void setHostTempo(double bpm, bool valid);
    void setMidiChannel(int ch);     // 0 = omni, 1..16
    const GlobalParams& globals() const { return global_; }

    // ---- channel strip and routing state
    void setMute(int ch, bool on);
    void setSolo(int ch, bool on);
    void setOutput(int ch, int bus); // 0 = MAIN, 1..6
    void setBusEnabled(int bus, bool on);

    // ---- MIDI settings per channel (parameters.md 3.9, voice.md 2 and 3)
    void setMidiNote(int ch, int note);
    void setVelocityCurve(int ch, int curve);    // 0 = LIN, 1..3 = LOG 1..3, 4..5 = OFFSET 1..2
    void setChromatic(int ch, bool on);
    void setChromaticChannel(int ch, int midiCh); // 1..16
    void setLearn(int ch, bool armed);           // the next note-on sets the channel's MIDI Note
    int midiNote(int ch) const { return midi_[size_t(ch)].note; }
    bool learnArmed(int ch) const { return midi_[size_t(ch)].learn; }

    // ---- note events. Both apply at the next renderFrame; in normal mode the voice starts at
    // that frame. velocity = MIDI velocity 1..127 (0 is a note-off and ignored).
    void noteOn(int ch, int velocity);
    void noteOnNote(int midiNote, int velocity, int midiChannel); // note map, chromatic, channel filter
    void audition(int ch) { noteOn(ch, 80); }
    // Incoming hits accepted per channel, for the editor's hit lights (any thread may poll).
    uint32_t hitCount(int ch) const { return hitCount_[size_t(ch)].load(std::memory_order_relaxed); }

    // Renders one frame. `inject`, when given, holds six tail inputs that replace the outputs of
    // the noise, tone and click generators in the tail (the generators keep running).
    void renderFrame(FrameOutput& out, const TailInput* inject = nullptr, FrameTaps* taps = nullptr);

    // ---- reference mode and test access
    void setReferenceClocks(const RefClocks& c);
    void setNoiseState(uint32_t s) { noise_.setState(s); }
    uint32_t noiseState() const { return noise_.state(); }
    uint16_t globalCounter() const { return counter_; }
    uint16_t channelCounter(int ch) const { return chCounter_[size_t(ch)]; }
    uint64_t framesRendered() const { return frames_; }
    uint16_t echoTicks() const { return echoTicks_; }

    // Derived control words and module state, for tests and the comparison tools.
    int32_t toneGain(int ch) const { return toneGain_[size_t(ch)]; }
    int32_t noiseWord(int ch) const { return noiseWord_[size_t(ch)]; }
    const Distortion& distortion(int ch) const { return dist_[size_t(ch)]; }
    const ChannelEq& eq(int ch) const { return eq_[size_t(ch)]; }
    const OutputStage& output() const { return output_; }
    const NoiseChannel& noise(int ch) const { return noiseCh_[size_t(ch)]; }
    int32_t channelNoiseWord(int ch) const { return lastWord_[size_t(ch)]; }
    const Click& click(int ch) const { return click_[size_t(ch)]; }
    int32_t pitchOffset(int ch) const { return pitchOffset_[size_t(ch)]; }
    const EchoList& echoList() const { return echoList_; }
    const EchoRing& echoRing() const { return echoRing_; }
    const ToneChannel& tone(int ch) const { return tone_[size_t(ch)]; }
    // Replaces the per-hit random values of the tone models (tone-common.md 11), for tests and
    // the comparison with the reference. nullptr restores the engine's own generator. The
    // source must outlive the engine or be reset before it is destroyed.
    void setToneRandom(ToneRandom* r) { random_ = r ? r : &ownRandom_; }
    // Voice starts of the last renderFrame call (channel, velocity after the curve, echo or hit).
    struct VoiceStart
    {
        int ch;
        int32_t vel;
        bool echo;
    };
    const std::vector<VoiceStart>& voiceStarts() const { return starts_; }

private:
    struct MidiSettings
    {
        int note = 36;
        int curve = 0;
        bool chromatic = false;
        int chromaticChannel = 1;
        bool learn = false;
    };
    struct Pending
    {
        int ch;
        int vel7;
        int32_t pitch;
    };

    void applyParam(int ch, Param p, int old);
    void updateMutes();
    int resolvedBus(int ch) const;
    NoiseEnvSettings envSettings(int ch) const;
    ToneSettings toneSettings(int ch) const;
    void latch(int ch);
    void trigger(int ch, int vel7, int32_t pitch);
    void runGroup(int ch, uint16_t n);
    void startHit(int ch, int vel7);
    void startEcho(const EchoTrigger& t);
    void choke(int ch);
    void purgeEcho(int ch);
    void boundaryNormal();
    void boundaryReference();
    uint64_t echoInterval() const; // frames, 32 fractional bits
    int echoTicksPerRepeat() const;
    EchoChannelParams echoParams(int ch) const;
    int32_t applyCurve(int ch, int32_t v) const;

    bool reference_;
    GlobalParams global_;
    double hostBpm_ = 120.0;
    bool hostValid_ = false;
    std::array<ChannelParams, kNumChannels> params_ {};
    std::array<ChannelState, kNumChannels> state_ {};
    std::array<MidiSettings, kNumChannels> midi_ {};
    std::array<bool, kNumBuses> busEnabled_ {};

    std::array<int32_t, kNumChannels> toneGain_ {}, noiseWord_ {};
    std::array<Distortion, kNumChannels> dist_ {};
    std::array<ChannelEq, kNumChannels> eq_ {};
    std::array<fx::Acc, kNumChannels> y_ {}; // EQ output of the previous frame
    OutputStage output_;

    NoiseSource noise_;
    std::array<NoiseChannel, kNumChannels> noiseCh_ {};
    std::array<Click, kNumChannels> click_ {};
    std::array<int32_t, kNumChannels> lastWord_ {};
    std::array<ToneChannel, kNumChannels> tone_ {};
    XorShiftRandom ownRandom_;
    ToneRandom* random_ = &ownRandom_;
    std::array<int32_t, kNumChannels> pitchOffset_ {};
    std::array<std::atomic<uint32_t>, kNumChannels> hitCount_ {};
    std::vector<VoiceStart> starts_;

    uint16_t counter_ = 0; // global frame counter
    uint64_t frames_ = 0;  // frames rendered = index of the next frame boundary's frame
    std::array<uint16_t, kNumChannels> chCounter_ {};

    // normal mode
    std::vector<Pending> pending_, notes_; // reserved, so the audio thread does not allocate
    std::vector<EchoTrigger> repeats_;
    EchoList echoList_;

    // reference mode
    RefClocks clocks_;
    int64_t nextEvent_ = 0, nextEchoTick_ = 0, nextEchoPop_ = 0;
    std::deque<Pending> eventQueue_;
    std::array<int, kNumChannels> midiSlot_ {};    // MIDI velocity, 0 = empty
    std::array<int32_t, kNumChannels> echoSlot_ {}; // Q15 velocity, 0 = empty
    uint16_t echoTicks_ = 0;
    uint16_t waveDue_ = 3;
    EchoRing echoRing_;
};
} // namespace syd
