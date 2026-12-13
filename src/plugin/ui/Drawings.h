// Live drawings on the channel page (decision 15): the tone level, the noise envelope and the
// noise filter curve. The two levels are measured: a hit of the channel's sound is rendered on
// an engine of its own (HitLevels) on a background thread, so every wave draws its own shape.
// All three use fixed axes, so turning a knob moves the curve instead of rescaling the plot:
// time 1 ms to 20 s on a log scale, level 0 to -60 dB, frequency 20 Hz to 20 kHz.
#pragma once

#include "Controls.h"
#include "HitLevels.h"

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace ui
{
// Renders hits for the level drawings on its own thread, the latest request first.
class HitAnalyser final : private juce::Thread
{
public:
    struct Result
    {
        syd::ChannelParams sound;
        // dB on the HitLevels grid, relative to the hard hit's peak of that part; NaN: no value
        // for that point (too short to hold a frame), -inf: silent. The soft hit (velocity 40,
        // where Dec Lo takes over) is only there when the part has Dec Lo on.
        std::vector<float> tone, noise, toneSoft, noiseSoft;
    };

    HitAnalyser();
    ~HitAnalyser() override;

    // The last result for channel ch (nullptr until the first one), and a new render when
    // `sound` differs from what was asked for that channel last. Message thread.
    std::shared_ptr<const Result> get(int ch, const syd::ChannelParams& sound);
    // Counts finished renders, for polling.
    uint32_t generation() const { return generation_.load(); }
    // Waits until nothing is asked or rendering (the snapshot tool).
    bool waitUntilIdle(int timeoutMs);

    // The channel's sound with everything that doesn't change the tone or noise level set to a
    // fixed value (Mix, filter, click, distortion, EQ, echo, level), so turning those starts
    // no render.
    static syd::ChannelParams levelSound(Context& ctx, int ch);

private:
    void run() override;
    static std::shared_ptr<Result> analyse(const syd::ChannelParams& sound, const std::function<bool()>& abort);

    juce::CriticalSection lock_;
    std::array<std::shared_ptr<const Result>, 6> results_ {};
    std::array<syd::ChannelParams, 6> asked_ {};
    std::array<bool, 6> askedAny_ {};
    int pendingCh_ = -1;
    syd::ChannelParams pendingSound_;
    std::atomic<bool> busy_ { false };
    std::atomic<uint32_t> generation_ { 0 };
};

// The tone level or the noise envelope of one hit.
class LevelView : public juce::Component
{
public:
    LevelView(Context& ctx, int ch, bool noise);
    void refresh();
    void paint(juce::Graphics&) override;

private:
    Context& ctx_;
    const int ch_;
    const bool noise_;
    std::shared_ptr<const HitAnalyser::Result> shown_;
    int shownDecay_ = -1;
    bool shownSilent_ = false;
};

class ToneEnvelopeView final : public LevelView
{
public:
    ToneEnvelopeView(Context& ctx, int ch) : LevelView(ctx, ch, false) {}
};

class NoiseEnvelopeView final : public LevelView
{
public:
    NoiseEnvelopeView(Context& ctx, int ch) : LevelView(ctx, ch, true) {}
};

// The noise filter's response (noise.md 4 and 5), with the gain law of each type, so resonance
// and type change the level as they do in the engine.
class FilterCurveView final : public juce::Component
{
public:
    FilterCurveView(Context& ctx, int ch);
    void refresh();
    void paint(juce::Graphics&) override;

private:
    Context& ctx_;
    const int ch_;
    std::array<int, 3> shown_ { -1, -1, -1 };
};

// The response of a noise filter type at Filter Freq and Res, in dB relative to LP12's pass
// band at Res 0 (for the drawing and its check).
double filterResponseDb(int type, int freq, int res, double hz);
} // namespace ui
