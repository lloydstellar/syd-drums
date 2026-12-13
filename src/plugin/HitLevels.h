// One hit of a channel sound rendered on an engine of its own, for the level drawings of the
// channel page: how loud the tone and the noise envelope are over time, measured instead of
// estimated, so every wave shows its own shape. Plain C++, no JUCE; runs on the editor's
// drawing thread, never on the audio thread. This engine is separate from the one that plays
// (EngineBridge), so the measurement never touches the sound.
#pragma once

#include "Engine.h"

#include <functional>
#include <vector>

namespace syd
{
struct HitLevels
{
    // The time grid: kPoints log-spaced points from kStart to kEnd seconds. Point k stands for
    // the time from t(k) to t(k + 1); point 0 also holds everything before kStart.
    static constexpr int kPoints = 400;
    static constexpr double kStart = 0.001, kEnd = 20.0;
    static double time(int k);

    // Per point: the tone's crests and the noise envelope.
    // tone: the largest crest that falls within the span. A crest is the largest absolute value of
    // one cycle of the tone output (from one upward zero crossing to the next, at most 30 ms), so
    // the curve follows the level of a low drum instead of dropping into its zero crossings.
    // noise: the largest envelope value (0..1) within the span.
    // A point without a crest, or too short to hold a frame, is marked false in toneFilled or
    // noiseFilled; points after the render stopped are silent.
    std::vector<double> tone, noise;
    std::vector<bool> toneFilled, noiseFilled;
    double seconds = 0; // how far the render went
    double toneEnd = 0, noiseEnd = 0; // the last moment each part was not silent
};

// Renders `sound` on channel 1 of a fresh engine, hit at `velocity` (velocity curve LIN), and
// measures both parts until both have stayed 70 dB under their peak for 150 ms, or until
// HitLevels::kEnd. Echo, Mix and the parts after the tone and noise generators don't take part.
// `abort` is asked now and then; the result is false when it said yes.
bool renderHitLevels(const ChannelParams& sound, int velocity, HitLevels& out, const std::function<bool()>& abort = {});
} // namespace syd
