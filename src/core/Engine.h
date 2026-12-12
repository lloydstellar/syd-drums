// The six-channel engine at the native rate (docs/spec/README.md, "Render order per frame").
//
// Built so far (PLAN phase 3, step 1): the channel tail (mix words, distortion, click insertion,
// EQ), level/pan/master with smoothing, the output sum with clipping, and the multi-out routing.
// The noise path, tone models and click generator are not built yet; until they are, a channel's
// tail input is zero unless a test feeds it through `TailInput`.
#pragma once

#include "Fixed.h"
#include "Output.h"
#include "Params.h"
#include "Program.h"
#include "Tail.h"

#include <array>
#include <cstdint>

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
    std::array<fx::Acc, kNumChannels> sum {};  // tail sum (section 2), 40-bit
    std::array<fx::Acc, kNumChannels> dist {}; // distortion output, 40-bit
    std::array<fx::Acc, kNumChannels> tail {}; // EQ input X_c, 32-bit word
    std::array<fx::Acc, kNumChannels> eq {};   // EQ output Y_c, 32-bit word
};

// Output words of one frame: bus 0 = MAIN, 1..6 = OUT 1..OUT 6; [0] = left, [1] = right.
// Signed 32-bit, full scale = 2^31.
using FrameOutput = std::array<std::array<int32_t, 2>, kNumBuses>;

class Engine
{
public:
    explicit Engine(bool referenceMode = false);

    bool referenceMode() const { return reference_; }

    // Kit parameters.
    void setParam(int ch, Param p, int value);
    int param(int ch, Param p) const { return params_[size_t(ch)][p]; }
    void setProgram(const Program& program); // all six channels; the echo tempo is not touched
    void setMasterLevel(int value);
    int masterLevel() const { return global_.masterLevel; }

    // Channel strip and routing state.
    void setMute(int ch, bool on);
    void setSolo(int ch, bool on);
    void setOutput(int ch, int bus); // 0 = MAIN, 1..6
    void setBusEnabled(int bus, bool on);

    // Renders one frame. `inject`, when given, holds six tail inputs that replace the (not yet
    // built) noise, tone and click generators.
    void renderFrame(FrameOutput& out, const TailInput* inject = nullptr, FrameTaps* taps = nullptr);

    uint16_t globalCounter() const { return counter_; }

    // Derived control words, for tests and the comparison tools.
    int32_t toneGain(int ch) const { return toneGain_[size_t(ch)]; }
    int32_t noiseWord(int ch) const { return noiseWord_[size_t(ch)]; }
    const Distortion& distortion(int ch) const { return dist_[size_t(ch)]; }
    const ChannelEq& eq(int ch) const { return eq_[size_t(ch)]; }
    const OutputStage& output() const { return output_; }

private:
    void applyParam(int ch, Param p);
    void updateMutes();
    int resolvedBus(int ch) const;

    bool reference_;
    GlobalParams global_;
    std::array<ChannelParams, kNumChannels> params_ {};
    std::array<ChannelState, kNumChannels> state_ {};
    std::array<bool, kNumBuses> busEnabled_ {};

    std::array<int32_t, kNumChannels> toneGain_ {}, noiseWord_ {};
    std::array<Distortion, kNumChannels> dist_ {};
    std::array<ChannelEq, kNumChannels> eq_ {};
    std::array<fx::Acc, kNumChannels> y_ {}; // EQ output of the previous frame
    OutputStage output_;

    uint16_t counter_ = 0; // global frame counter
};
} // namespace syd
