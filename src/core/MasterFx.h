// Master effects on the main output (decision 23, docs/spec/master-fx.md): Compressor, Drive,
// Crunch and Transients, in that order. They are not part of the original instrument; the four
// controls take their idea from the drum bus processors found in DAWs. They run after the
// resampler, at the host rate, in float.
//
// With all four amounts at their off position the effects pass the signal through untouched, bit
// for bit, so the default sound stays the engine's sound. Turning any amount up fades the
// processed signal in over 20 ms; turning the last one off fades it out again, after which the
// effects are bypassed and their state is cleared.
//
// The output depends only on the samples and the settings, not on how the caller splits the work
// into blocks. Settings take effect at the first sample after set() and are smoothed per sample.
// No allocation after prepare().
#pragma once

#include <array>
#include <cstddef>

namespace syd
{
// A 2x polyphase IIR half-band filter: two chains of first-order allpass sections at the low rate
// (H(z) = (A0(z^2) + z^-1 A1(z^2)) / 2). Used to oversample Drive and Crunch.
class HalfBand
{
public:
    static constexpr int kMaxCoefs = 12;

    // Elliptic design: `count` coefficients for a transition band of `transition` (a fraction of
    // the high rate, 0 < transition < 0.25); more coefficients give a deeper stop band.
    void design(int count, double transition);
    void reset();

    // Upsampling: one low-rate sample in, two high-rate samples out (earlier one first).
    void up(float in, float& out0, float& out1);
    // Downsampling: two high-rate samples in (earlier one first), one low-rate sample out.
    float down(float in0, float in1);

    int count() const { return count_; }
    double coef(int i) const { return coefs_[std::size_t(i)]; }

private:
    float chain(int path, float x);

    int count_ = 0;
    std::array<double, kMaxCoefs> coefs_ {};
    std::array<float, kMaxCoefs> x1_ {}, y1_ {};
};

class MasterFx
{
public:
    // Amounts 0..1; Transients -1..1 (0 = off).
    struct Settings
    {
        float compressor = 0, drive = 0, crunch = 0, transients = 0;
        bool any() const { return compressor > 0 || drive > 0 || crunch > 0 || transients != 0; }
        bool operator==(const Settings&) const = default;
    };

    void prepare(double sampleRate);
    void reset();
    void set(const Settings& s) { target_ = s; }
    const Settings& settings() const { return target_; }

    // True while the effects process (an amount is on, or the fade-out still runs).
    bool active() const { return wet_ > 0.0f || target_.any(); }

    // In place, stereo.
    void process(float* left, float* right, int n);

    int oversampling() const { return os_; } // 4 up to 50 kHz, 2 up to 100 kHz, 1 above

private:
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float z1 = 0, z2 = 0;
        float run(float x)
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    struct Channel
    {
        HalfBand up1, up2, down1, down2; // 2x stages: base <-> 2x, 2x <-> 4x
        Biquad crunchBand;               // high-pass: the band Crunch works on (above 600 Hz)
        float crunchSmooth = 0;          // low-pass on what Crunch adds
        float dcX = 0, dcY = 0;          // DC blocker after the Drive's asymmetry
        Biquad transientDetect;          // high-pass at 100 Hz for the envelope followers
        float splitX = 0, splitY = 0;    // first-order high-pass at 100 Hz the Transients gain works on
    };

    void updateDerived();
    float drive(float x) const;
    float crunch(Channel& c, float x) const;
    float oversampled(Channel& c, float x);

    double fs_ = 48000;
    int os_ = 4;
    Settings target_, now_;
    float wet_ = 0, wetStep_ = 0, smooth_ = 0;
    std::array<Channel, 2> ch_ {};

    // derived from now_, refreshed when it moves
    Settings derivedFor_ { -1, -1, -1, -2 };
    float compThreshold_ = 0, compSlope_ = 0, compMakeup_ = 0;
    float driveGain_ = 1, driveBias_ = 0, driveBiasOut_ = 0, drivePost_ = 1, driveBlend_ = 0;
    float crunchGain_ = 1, crunchOut_ = 1, crunchMix_ = 0;
    float attackAmount_ = 0, sustainAmount_ = 0;

    // compressor
    float compGain_ = 0, compAttack_ = 0, compRelease_ = 0;
    // transients
    float envFast_ = 0, envSlowAttack_ = 0, envSlowRelease_ = 0, transientGain_ = 0;
    float tFastAttack_ = 0, tFastRelease_ = 0, tSlowAttack_ = 0, tSlowRelease_ = 0, tGainSmooth_ = 0;
    // fixed filter coefficients at the oversampled rate
    float crunchSmoothCoef_ = 0, dcCoef_ = 0, splitB0_ = 1, splitA1_ = 0;
};
} // namespace syd
