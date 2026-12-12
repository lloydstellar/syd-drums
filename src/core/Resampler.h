// Resampling from the engine rate (38,085.9375 Hz) to the host rate
// (docs/spec/effects-and-output.md section 9).
//
// A polyphase windowed-sinc interpolator driven by the exact rational ratio
// host / engine = L / M (for example 2048 / 1625 at 48 kHz). The read position of every host
// sample is an exact fraction, so there is no drift over any length, and the output depends only
// on the sample index: not on how the caller splits the work into blocks.
//
// Timing. Host sample k shows the signal at engine time (k - latency) * M / L, where `latency` is
// a whole number of host samples, the same at every frequency (the kernel is symmetric). An event
// at host sample h belongs at engine time h * M / L and takes effect before engine frame
// ceil(h * M / L) (voice.md section 4), so it is heard `latency` samples after h, like the audio.
//
// Use:
//   - push engine frames until framesPushed() == framesNeeded(), then pull one host sample;
//   - apply an event at host sample h right before pushing frame frameForHostSample(h).
// The latency is large enough that, while pulling the samples of one host block, no frame is ever
// needed that an event of a later block could still change.
#pragma once

#include <cstdint>
#include <vector>

namespace syd
{
class Resampler
{
public:
    static constexpr int kHalfTaps = 32;  // kernel half length in engine frames (upsampling)
    static constexpr int kPhases = 1024;  // coefficient table rows per engine frame
    static constexpr int kMaxChannels = 16;

    // hostRate is rounded to whole Hz. numChannels <= kMaxChannels. Resets the stream.
    void setup(double hostRate, int numChannels);
    void reset();

    // host rate / engine rate = L / M, reduced.
    int64_t ratioL() const { return L_; }
    int64_t ratioM() const { return M_; }
    int hostRate() const { return hostRate_; }
    int numChannels() const { return channels_; }
    int taps() const { return taps_; }

    // Total latency in host samples, constant for a given host rate.
    int latency() const { return latency_; }

    int64_t framesPushed() const { return pushed_; }
    int64_t samplesPulled() const { return pulled_; }

    // Engine frames that must have been pushed before the next host sample can be pulled.
    int64_t framesNeeded() const { return framesNeededFor(pulled_); }
    int64_t framesNeededFor(int64_t hostSample) const;

    // The engine frame before which an event at host sample h takes effect: ceil(h * M / L).
    int64_t frameForHostSample(int64_t hostSample) const;

    // One engine frame, numChannels values.
    void push(const float* frame);

    // The next host sample, numChannels values. Channels whose bit is clear in activeMask are
    // not computed and come out as 0.
    void pull(float* out, uint32_t activeMask = 0xFFFFFFFFu);

private:
    void buildTable(double cutoff, int halfTaps);

    int hostRate_ = 0;
    int64_t L_ = 1, M_ = 1;
    int channels_ = 0;
    int halfTaps_ = kHalfTaps; // in engine frames, longer when downsampling
    int taps_ = 2 * kHalfTaps;
    int latency_ = 0;

    // Row q (0..kPhases) holds the taps for the fractional position q / kPhases; delta_ holds
    // row q+1 minus row q for the linear interpolation between rows.
    std::vector<float> table_, delta_;
    std::vector<float> coef_; // the current host sample's taps

    // Per channel a ring of ringSize_ frames stored twice, so a window of taps_ frames is always
    // contiguous.
    int ringSize_ = 0;
    std::vector<float> ring_;

    int64_t pushed_ = 0;
    int64_t pulled_ = 0;
};
} // namespace syd
