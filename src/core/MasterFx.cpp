#include "MasterFx.h"

#include <algorithm>
#include <cmath>

namespace syd
{
namespace
{
constexpr double kPi = 3.14159265358979323846;

float dbToGain(float db) { return std::exp(db * 0.11512925465f); } // 10^(db / 20); exactly 1 at 0 dB
float gainToDb(float g) { return 20.0f * std::log10(std::max(g, 1e-9f)); }

// The voicing (docs/spec/master-fx.md 3). Levels in dB relative to full scale.

// Compressor: soft knee, ratio and threshold follow the amount, makeup gain restores part of
// the reduction a loud hit gets. Fast attack, medium release.
constexpr float kCompThresholdTop = -6.0f, kCompThresholdRange = 18.0f; // threshold -6 .. -24 dB
constexpr float kCompRatioRange = 3.0f;                                 // ratio 1:1 .. 4:1
constexpr float kCompKnee = 8.0f;
constexpr float kCompMakeupRef = -6.0f, kCompMakeupShare = 0.85f;
constexpr double kCompAttackS = 0.0002, kCompReleaseS = 0.1;

// Drive: soft waveshaping (tanh) with a little asymmetry for even harmonics. The input gain
// rises to +20 dB; the output is scaled so a signal at 0.35 (-9 dB) keeps its level. The shaper
// fades in over the first 20 % of the knob.
constexpr float kDriveMaxDb = 20.0f, kDriveRef = 0.35f, kDriveBias = 0.15f, kDriveFadeIn = 5.0f;
constexpr double kDcHz = 5.0;

// Crunch: a sine shaper on the band above 600 Hz. Small signals get louder, loud ones fold over,
// which gives the grit. What it adds is smoothed above 12 kHz.
constexpr double kCrunchSplitHz = 600.0, kCrunchSmoothHz = 12000.0;
constexpr float kCrunchMaxGain = 15.0f, kCrunchOutExp = -0.6f;

// Transients: on the band above 100 Hz. A fast and a slow envelope follower find the attack of
// each hit; a slow release against a fast release finds its sustain. Positive amounts raise both,
// negative amounts raise the attack a little and lower the sustain.
constexpr double kTransientSplitHz = 100.0;
constexpr double kFastAttackS = 0.0005, kFastReleaseS = 0.03, kSlowAttackS = 0.02, kSlowReleaseS = 0.4;
constexpr double kTransientGainS = 0.001;
constexpr float kAttackScale = 0.3f, kSustainScale = 0.8f;
constexpr float kAttackMaxDb = 6.0f, kSustainMaxDb = 8.0f, kSustainMinDb = -15.0f, kTotalMaxDb = 8.0f;
constexpr float kAttackSpanDb = 6.0f; // an attack measure this large keeps the sustain stage out
constexpr float kNegativeAttack = 0.3f;
constexpr float kGateDb = -66.0f, kGateRangeDb = 12.0f; // below this the band is left alone

constexpr double kSettingSmoothS = 0.015, kFadeS = 0.02;

float coefFor(double seconds, double rate) { return float(std::exp(-1.0 / (seconds * rate))); }

// RBJ low-pass or high-pass with Q = 1/sqrt(2) (Butterworth).
template <class B>
void butterworth(B& q, bool high, double f, double rate)
{
    const double w = 2.0 * kPi * f / rate, cw = std::cos(w), alpha = std::sin(w) / (2.0 * std::sqrt(0.5));
    const double a0 = 1.0 + alpha;
    q.b0 = float((high ? 1.0 + cw : 1.0 - cw) / 2.0 / a0);
    q.b1 = float((high ? -(1.0 + cw) : 1.0 - cw) / a0);
    q.b2 = q.b0;
    q.a1 = float(-2.0 * cw / a0);
    q.a2 = float((1.0 - alpha) / a0);
    q.z1 = q.z2 = 0;
}

// Elliptic half-band design after the classic polyphase IIR method (as in Laurent de Soras' HIIR).
double accNum(double q, int order, int c)
{
    double acc = 0.0;
    for (int i = 0, sign = 1;; ++i, sign = -sign)
    {
        const double p = std::pow(q, double(i * (i + 1)));
        acc += p * std::sin(double((2 * i + 1) * c) * kPi / order) * sign;
        if (p < 1e-100)
            break;
    }
    return acc;
}

double accDen(double q, int order, int c)
{
    double acc = 0.0;
    for (int i = 1, sign = -1;; ++i, sign = -sign)
    {
        const double p = std::pow(q, double(i * i));
        acc += p * std::cos(double(2 * i * c) * kPi / order) * sign;
        if (p < 1e-100)
            break;
    }
    return acc;
}
} // namespace

//==============================================================================
void HalfBand::design(int count, double transition)
{
    count_ = std::clamp(count, 1, kMaxCoefs);
    double k = std::tan((1.0 - transition * 2.0) * kPi / 4.0);
    k *= k;
    const double kk = std::pow(1.0 - k * k, 0.25);
    const double e = 0.5 * (1.0 - kk) / (1.0 + kk);
    const double e2 = e * e, e4 = e2 * e2;
    const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
    const int order = 2 * count_ + 1;
    for (int i = 0; i < count_; ++i)
    {
        const double num = accNum(q, order, i + 1) * std::pow(q, 0.25);
        const double den = accDen(q, order, i + 1) + 0.5;
        const double ww = num / den, wwsq = ww * ww;
        const double x = std::sqrt((1.0 - wwsq * k) * (1.0 - wwsq / k)) / (1.0 + wwsq);
        coefs_[size_t(i)] = (1.0 - x) / (1.0 + x);
    }
    reset();
}

void HalfBand::reset()
{
    x1_.fill(0.0f);
    y1_.fill(0.0f);
}

// Path 0 runs the even coefficients, path 1 the odd ones.
float HalfBand::chain(int path, float x)
{
    for (int i = path; i < count_; i += 2)
    {
        const float y = float(coefs_[size_t(i)]) * (x - y1_[size_t(i)]) + x1_[size_t(i)];
        x1_[size_t(i)] = x;
        y1_[size_t(i)] = y;
        x = y;
    }
    return x;
}

void HalfBand::up(float in, float& out0, float& out1)
{
    out0 = chain(0, in);
    out1 = chain(1, in);
}

float HalfBand::down(float in0, float in1) { return 0.5f * (chain(0, in1) + chain(1, in0)); }

//==============================================================================
void MasterFx::prepare(double sampleRate)
{
    fs_ = sampleRate > 0 ? sampleRate : 48000.0;
    os_ = fs_ <= 50000.0 ? 4 : fs_ <= 100000.0 ? 2 : 1;
    const double osRate = fs_ * os_;
    for (auto& c : ch_)
    {
        // base <-> 2x: flat to 0.45 of the base rate; 2x <-> 4x: only what is below the base
        // rate's Nyquist has to pass, so the transition can be wide
        c.up1.design(10, 0.04);
        c.down1.design(10, 0.04);
        c.up2.design(4, 0.13);
        c.down2.design(4, 0.13);
        butterworth(c.crunchBand, true, kCrunchSplitHz, osRate);
        butterworth(c.transientDetect, true, kTransientSplitHz, fs_);
    }
    crunchSmoothCoef_ = float(std::exp(-2.0 * kPi * std::min(kCrunchSmoothHz, 0.45 * osRate) / osRate));
    dcCoef_ = float(std::exp(-2.0 * kPi * kDcHz / fs_));
    {
        const double w = std::tan(kPi * kTransientSplitHz / fs_);
        splitB0_ = float(1.0 / (1.0 + w));
        splitA1_ = float((w - 1.0) / (w + 1.0));
    }
    compAttack_ = coefFor(kCompAttackS, fs_);
    compRelease_ = coefFor(kCompReleaseS, fs_);
    tFastAttack_ = coefFor(kFastAttackS, fs_);
    tFastRelease_ = coefFor(kFastReleaseS, fs_);
    tSlowAttack_ = coefFor(kSlowAttackS, fs_);
    tSlowRelease_ = coefFor(kSlowReleaseS, fs_);
    tGainSmooth_ = 1.0f - coefFor(kTransientGainS, fs_);
    smooth_ = 1.0f - coefFor(kSettingSmoothS, fs_);
    wetStep_ = float(1.0 / (kFadeS * fs_));
    reset();
}

void MasterFx::reset()
{
    for (auto& c : ch_)
    {
        c.up1.reset();
        c.up2.reset();
        c.down1.reset();
        c.down2.reset();
        c.crunchBand.z1 = c.crunchBand.z2 = 0;
        c.transientDetect.z1 = c.transientDetect.z2 = 0;
        c.crunchSmooth = c.dcX = c.dcY = c.splitX = c.splitY = 0;
    }
    wet_ = 0;
    now_ = target_;
    derivedFor_ = { -1, -1, -1, -2 };
    compGain_ = 0;
    envFast_ = envSlowAttack_ = envSlowRelease_ = transientGain_ = 0;
}

void MasterFx::updateDerived()
{
    derivedFor_ = now_;

    const float c = now_.compressor;
    compThreshold_ = kCompThresholdTop - kCompThresholdRange * c;
    compSlope_ = 1.0f - 1.0f / (1.0f + kCompRatioRange * c);
    {
        // the static reduction at the reference level, with the knee
        const float over = kCompMakeupRef - compThreshold_;
        float reduction = 0;
        if (2.0f * over > kCompKnee)
            reduction = compSlope_ * over;
        else if (2.0f * over > -kCompKnee)
            reduction = compSlope_ * (over + kCompKnee / 2) * (over + kCompKnee / 2) / (2.0f * kCompKnee);
        compMakeup_ = kCompMakeupShare * reduction;
    }

    const float d = now_.drive;
    driveGain_ = dbToGain(kDriveMaxDb * d);
    driveBias_ = kDriveBias * d;
    driveBiasOut_ = std::tanh(driveBias_);
    drivePost_ = kDriveRef / (std::tanh(driveGain_ * kDriveRef + driveBias_) - driveBiasOut_);
    driveBlend_ = std::min(1.0f, d * kDriveFadeIn);

    const float k = now_.crunch;
    crunchGain_ = 1.0f + kCrunchMaxGain * k;
    crunchOut_ = std::pow(crunchGain_, kCrunchOutExp);
    crunchMix_ = k;

    const float t = now_.transients;
    attackAmount_ = t >= 0 ? t : -t * kNegativeAttack;
    sustainAmount_ = t;
}

float MasterFx::drive(float x) const
{
    if (driveBlend_ <= 0)
        return x;
    const float shaped = (std::tanh(driveGain_ * x + driveBias_) - driveBiasOut_) * drivePost_;
    return x + driveBlend_ * (shaped - x);
}

float MasterFx::crunch(Channel& c, float x) const
{
    const float band = c.crunchBand.run(x);
    if (crunchMix_ <= 0) // off: only what it added still dies away
    {
        c.crunchSmooth *= crunchSmoothCoef_;
        return x + c.crunchSmooth;
    }
    const float folded = std::sin(crunchGain_ * band) * crunchOut_;
    // what Crunch changes in the band, smoothed above 12 kHz
    const float change = crunchMix_ * (folded - band);
    c.crunchSmooth = change + crunchSmoothCoef_ * (c.crunchSmooth - change);
    return x + c.crunchSmooth;
}

float MasterFx::oversampled(Channel& c, float x)
{
    if (os_ == 1)
        return crunch(c, drive(x));
    float a, b;
    c.up1.up(x, a, b);
    if (os_ == 2)
        return c.down1.down(crunch(c, drive(a)), crunch(c, drive(b)));
    float s[4];
    c.up2.up(a, s[0], s[1]);
    c.up2.up(b, s[2], s[3]);
    for (float& v : s)
        v = crunch(c, drive(v));
    a = c.down2.down(s[0], s[1]);
    b = c.down2.down(s[2], s[3]);
    return c.down1.down(a, b);
}

void MasterFx::process(float* left, float* right, int n)
{
    if (!active())
        return;
    const bool on = target_.any();
    float* io[2] = { left, right };
    for (int i = 0; i < n; ++i)
    {
        wet_ = on ? std::min(1.0f, wet_ + wetStep_) : wet_ - wetStep_;
        if (wet_ <= 0.0f)
        {
            reset(); // the fade-out is over: bypass from here on
            return;
        }
        auto glide = [this](float& v, float to)
        {
            v += smooth_ * (to - v);
            if (std::abs(to - v) < 1e-4f)
                v = to;
        };
        glide(now_.compressor, target_.compressor);
        glide(now_.drive, target_.drive);
        glide(now_.crunch, target_.crunch);
        glide(now_.transients, target_.transients);
        if (!(now_ == derivedFor_))
            updateDerived();

        const float dry[2] = { left[i], right[i] };
        float v[2] = { dry[0], dry[1] };

        // Compressor, stereo linked, gain computed in dB; off and released, it is skipped
        if (compSlope_ > 0 || compGain_ < -1e-4f)
        {
            const float level = gainToDb(std::max(std::abs(v[0]), std::abs(v[1])));
            const float over = level - compThreshold_;
            float target = 0;
            if (2.0f * over > kCompKnee)
                target = -compSlope_ * over;
            else if (2.0f * over > -kCompKnee)
                target = -compSlope_ * (over + kCompKnee / 2) * (over + kCompKnee / 2) / (2.0f * kCompKnee);
            const float coef = target < compGain_ ? compAttack_ : compRelease_;
            compGain_ = target + coef * (compGain_ - target);
            const float g = dbToGain(compGain_ + compMakeup_);
            v[0] *= g;
            v[1] *= g;
        }
        else
            compGain_ = 0;

        // Drive and Crunch, oversampled, then the DC the Drive's asymmetry leaves
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch_[size_t(c)];
            const float x = oversampled(s, v[c]);
            s.dcY = x - s.dcX + dcCoef_ * s.dcY;
            s.dcX = x;
            v[c] = x + driveBlend_ * (s.dcY - x); // only as far as the shaper is in
        }

        // Transients on the band above 100 Hz, stereo linked
        {
            const float e = std::max(std::abs(ch_[0].transientDetect.run(v[0])), std::abs(ch_[1].transientDetect.run(v[1])));
            auto follow = [e](float& env, float attack, float release)
            { env = e + (e > env ? attack : release) * (env - e); };
            follow(envFast_, tFastAttack_, tFastRelease_);
            // the slow attack trails the fast envelope on the way up and meets it on the way
            // down, so the attack measure lives only in the first tens of milliseconds of a hit
            envSlowAttack_ = envFast_ > envSlowAttack_ ? envFast_ + tSlowAttack_ * (envSlowAttack_ - envFast_) : envFast_;
            follow(envSlowRelease_, tFastAttack_, tSlowRelease_);
            float db = 0;
            if (attackAmount_ != 0 || sustainAmount_ != 0)
            {
                constexpr float eps = 1e-6f;
                const float attack = std::max(0.0f, gainToDb((envFast_ + eps) / (envSlowAttack_ + eps)));
                const float sustain = std::max(0.0f, gainToDb((envSlowRelease_ + eps) / (envFast_ + eps)));
                const float gate = std::clamp((gainToDb(envSlowRelease_) - kGateDb) / kGateRangeDb, 0.0f, 1.0f);
                // the sustain stage keeps out of the next hit's attack, where the slow release
                // still holds the previous hit
                const float tail = std::clamp(1.0f - attack / kAttackSpanDb, 0.0f, 1.0f);
                db = gate * std::min(kTotalMaxDb, std::min(kAttackMaxDb, attackAmount_ * kAttackScale * attack)
                                                      + tail * std::clamp(sustainAmount_ * kSustainScale * sustain, kSustainMinDb, kSustainMaxDb));
            }
            transientGain_ += tGainSmooth_ * (db - transientGain_);
            // the gain goes on a first-order split: its two bands are a quarter turn apart at
            // every frequency, so raising the upper band always adds level and the split itself
            // is exact (low + band = input)
            const float g = dbToGain(transientGain_);
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch_[size_t(c)];
                const float band = splitB0_ * (v[c] - s.splitX) - splitA1_ * s.splitY;
                s.splitX = v[c];
                s.splitY = band;
                v[c] += band * (g - 1.0f);
            }
        }

        for (int c = 0; c < 2; ++c)
            io[c][i] = dry[c] + wet_ * (v[c] - dry[c]);
    }
}
} // namespace syd
