#include "Resampler.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numeric>

namespace syd
{
namespace
{
constexpr double kPi = 3.14159265358979323846;

// The engine rate as a fraction: 78,000,000 / 2048 Hz.
constexpr int64_t kEngineNum = 78000000;
constexpr int64_t kEngineDen = 2048;
constexpr double kEngineRate = double(kEngineNum) / double(kEngineDen);

// Response targets (effects-and-output.md 9, item 4): flat to 17 kHz, and at least 90 dB down
// from 21.0 kHz, the image of 17.1 kHz content when upsampling. The Kaiser window is designed
// for 100 dB so the table interpolation and float arithmetic stay well inside the target.
constexpr double kPassHz = 17000.0;
constexpr double kStopHz = kEngineRate - 17100.0; // 20,985.9 Hz
constexpr double kAttenuationDb = 100.0;

int64_t floorDiv(int64_t a, int64_t b)
{
    const int64_t q = a / b;
    return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}

int64_t ceilDiv(int64_t a, int64_t b) { return -floorDiv(-a, b); }

double besselI0(double x)
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 100; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
        if (term < 1e-17 * sum)
            break;
    }
    return sum;
}

int nextPow2(int n)
{
    int p = 1;
    while (p < n)
        p <<= 1;
    return p;
}
} // namespace

void Resampler::setup(double hostRate, int numChannels)
{
    hostRate_ = int(std::llround(hostRate));
    if (hostRate_ < 1)
        hostRate_ = 1;
    channels_ = std::clamp(numChannels, 1, kMaxChannels);

    // host / engine = hostRate * 2048 / 78,000,000, reduced
    const int64_t num = int64_t(hostRate_) * kEngineDen;
    const int64_t g = std::gcd(num, kEngineNum);
    L_ = num / g;
    M_ = kEngineNum / g;

    double cutoff; // cycles per engine frame
    if (L_ >= M_)
    {
        halfTaps_ = kHalfTaps;
        cutoff = 0.5 * (kPassHz + kStopHz) / kEngineRate;
    }
    else
    {
        // Host rate below the engine rate: an anti-alias low-pass that is down by the full
        // attenuation at the host's Nyquist frequency, with the same relative transition width.
        const double stretch = double(M_) / double(L_);
        halfTaps_ = int(std::ceil(kHalfTaps * stretch));
        const double stop = 0.5 * hostRate_;
        const double pass = stop - (kStopHz - kPassHz) / stretch;
        cutoff = 0.5 * (pass + stop) / kEngineRate;
    }
    taps_ = 2 * halfTaps_;

    // smallest whole number of host samples that covers the kernel's half length
    latency_ = int(ceilDiv(int64_t(halfTaps_) * L_, M_));

    buildTable(cutoff, halfTaps_);
    coef_.assign(size_t(taps_), 0.0f);
    ringSize_ = nextPow2(taps_ + 2 * int(M_ / L_) + 64);
    ring_.assign(size_t(channels_) * 2 * size_t(ringSize_), 0.0f);
    reset();
}

void Resampler::buildTable(double cutoff, int halfTaps)
{
    const double beta = 0.1102 * (kAttenuationDb - 8.7);
    const double i0beta = besselI0(beta);
    auto kernel = [&](double t)
    {
        if (std::abs(t) >= halfTaps)
            return 0.0;
        const double x = 2.0 * cutoff * t;
        const double sinc = x == 0.0 ? 1.0 : std::sin(kPi * x) / (kPi * x);
        const double w = t / halfTaps;
        return 2.0 * cutoff * sinc * besselI0(beta * std::sqrt(1.0 - w * w)) / i0beta;
    };

    const int taps = 2 * halfTaps;
    std::vector<double> t(size_t(kPhases + 1) * size_t(taps));
    double dc = 0.0;
    for (int q = 0; q <= kPhases; ++q)
    {
        const double frac = double(q) / kPhases;
        for (int j = 0; j < taps; ++j)
        {
            const double v = kernel(frac + (halfTaps - 1) - j);
            t[size_t(q) * size_t(taps) + size_t(j)] = v;
            if (q < kPhases)
                dc += v;
        }
    }
    const double scale = double(kPhases) / dc; // average gain at DC = 1

    table_.assign(t.size(), 0.0f);
    delta_.assign(t.size(), 0.0f);
    for (size_t i = 0; i < t.size(); ++i)
        table_[i] = float(t[i] * scale);
    for (int q = 0; q < kPhases; ++q)
        for (int j = 0; j < taps; ++j)
        {
            const size_t i = size_t(q) * size_t(taps) + size_t(j);
            delta_[i] = float((t[i + size_t(taps)] - t[i]) * scale);
        }
}

void Resampler::reset()
{
    std::fill(ring_.begin(), ring_.end(), 0.0f);
    pushed_ = 0;
    pulled_ = 0;
}

int64_t Resampler::framesNeededFor(int64_t hostSample) const
{
    const int64_t base = floorDiv((hostSample - latency_) * M_, L_);
    return base + halfTaps_ + 1;
}

int64_t Resampler::frameForHostSample(int64_t hostSample) const { return ceilDiv(hostSample * M_, L_); }

void Resampler::push(const float* frame)
{
    const int i = int(pushed_ & (ringSize_ - 1));
    for (int c = 0; c < channels_; ++c)
    {
        float* r = ring_.data() + size_t(c) * 2 * size_t(ringSize_);
        r[i] = frame[c];
        r[i + ringSize_] = frame[c];
    }
    ++pushed_;
}

void Resampler::pull(float* out, uint32_t activeMask)
{
    // exact read position of this host sample in engine frames: base + rem / L
    const int64_t p = (pulled_ - latency_) * M_;
    const int64_t base = floorDiv(p, L_);
    const int64_t rem = p - base * L_;
    const int64_t qpos = rem * kPhases;
    const int64_t q = qpos / L_;
    const float w = float(double(qpos - q * L_) / double(L_));
    assert(pushed_ >= base + halfTaps_ + 1);

    const float* row = table_.data() + size_t(q) * size_t(taps_);
    const float* drow = delta_.data() + size_t(q) * size_t(taps_);
    for (int j = 0; j < taps_; ++j)
        coef_[size_t(j)] = row[j] + w * drow[j];

    const int start = int((base - halfTaps_ + 1) & (ringSize_ - 1));
    for (int c = 0; c < channels_; ++c)
    {
        if ((activeMask >> c & 1u) == 0)
        {
            out[c] = 0.0f;
            continue;
        }
        const float* x = ring_.data() + size_t(c) * 2 * size_t(ringSize_) + size_t(start);
        float sum = 0.0f;
        for (int j = 0; j < taps_; ++j)
            sum += coef_[size_t(j)] * x[j];
        out[c] = sum;
    }
    ++pulled_;
}
} // namespace syd
