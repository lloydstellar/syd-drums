// Measures the resampler against effects-and-output.md section 9: passband flatness, image and
// alias level, latency, independence from the block size, event timing and speed. Exits with 1
// when a requirement is not met.
//
//   syd-resampler-check [--verbose]

#include "Resampler.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kFs = 78000000.0 / 2048.0;

bool verbose = false;
int failures = 0;

void check(bool ok, const char* what, int rate, double value)
{
    if (!ok)
    {
        ++failures;
        std::printf("  FAIL %s at %d Hz: %.6g\n", what, rate, value);
    }
}

struct Fit
{
    double gainDb;
    double residualDb; // everything except the fitted sine, relative to it
    double delayError; // host samples
};

// Feeds a sine of frequency f into channel 0 and fits the output against the ideal, delayed by
// the reported latency.
Fit measureSine(syd::Resampler& rs, double f)
{
    rs.reset();
    const int rate = rs.hostRate();
    const int64_t warm = rs.latency() + int64_t(rs.taps() * double(rs.ratioL()) / double(rs.ratioM())) + 64;
    const int64_t n = 1 << 16;
    std::vector<double> y(size_t(warm + n));
    float frame[syd::Resampler::kMaxChannels] {};
    float out[syd::Resampler::kMaxChannels] {};
    for (auto& v : y)
    {
        while (rs.framesPushed() < rs.framesNeeded())
        {
            frame[0] = float(0.5 * std::sin(2.0 * kPi * f * double(rs.framesPushed()) / kFs));
            rs.push(frame);
        }
        rs.pull(out, 1u);
        v = out[0];
    }

    // least squares a sin + b cos over k' = k - latency
    const double w = 2.0 * kPi * f / rate;
    double ss = 0, cc = 0, sc = 0, ys = 0, yc = 0;
    for (int64_t k = warm; k < warm + n; ++k)
    {
        const double ph = w * double(k - rs.latency());
        const double s = std::sin(ph), c = std::cos(ph);
        ss += s * s;
        cc += c * c;
        sc += s * c;
        ys += y[size_t(k)] * s;
        yc += y[size_t(k)] * c;
    }
    const double det = ss * cc - sc * sc;
    const double a = (ys * cc - yc * sc) / det;
    const double b = (yc * ss - ys * sc) / det;
    double res = 0;
    for (int64_t k = warm; k < warm + n; ++k)
    {
        const double ph = w * double(k - rs.latency());
        const double e = y[size_t(k)] - a * std::sin(ph) - b * std::cos(ph);
        res += e * e;
    }
    const double amp = std::sqrt(a * a + b * b);
    Fit fit;
    fit.gainDb = 20.0 * std::log10(amp / 0.5);
    fit.residualDb = 10.0 * std::log10(res / double(n) / (amp * amp / 2.0));
    fit.delayError = -std::atan2(b, a) / w; // a sine delayed by d gives b = -a tan(w d)
    return fit;
}

// A broadband test signal, the same for every run.
float noise(int64_t n, int c)
{
    uint32_t x = uint32_t(n) * 2654435761u + uint32_t(c) * 40503u + 12345u;
    x ^= x >> 13;
    x *= 0x5bd1e995u;
    x ^= x >> 15;
    return float(int32_t(x)) / 2147483648.0f * 0.5f;
}

// Renders `total` host samples the way the plugin does: per block, frames up to the block's
// first event frame are pushed first, then frames on demand. Returns channel 0 and 1.
std::vector<float> runBlocks(syd::Resampler& rs, int64_t total, const std::vector<int>& sizes)
{
    rs.reset();
    std::vector<float> y;
    float frame[syd::Resampler::kMaxChannels] {};
    float out[syd::Resampler::kMaxChannels] {};
    int64_t h = 0;
    size_t s = 0;
    while (h < total)
    {
        const int n = int(std::min<int64_t>(sizes[s++ % sizes.size()], total - h));
        const int64_t f0 = rs.frameForHostSample(h);
        while (rs.framesPushed() < f0)
        {
            for (int c = 0; c < rs.numChannels(); ++c)
                frame[c] = noise(rs.framesPushed(), c);
            rs.push(frame);
        }
        for (int i = 0; i < n; ++i)
        {
            while (rs.framesPushed() < rs.framesNeeded())
            {
                for (int c = 0; c < rs.numChannels(); ++c)
                    frame[c] = noise(rs.framesPushed(), c);
                rs.push(frame);
            }
            rs.pull(out, 3u);
            y.push_back(out[0]);
            y.push_back(out[1]);
        }
        h += n;
    }
    return y;
}

// An event at host sample h produces an impulse in the engine frame where it takes effect. The
// output peak must sit at h + latency, plus the wait for the next engine frame.
void checkEventTiming(syd::Resampler& rs)
{
    const double framesPerSample = double(rs.ratioM()) / double(rs.ratioL());
    for (int64_t h : { 1000, 1001, 1002, 1003, 1007, 4099 })
    {
        rs.reset();
        const int64_t fe = rs.frameForHostSample(h);
        float frame[syd::Resampler::kMaxChannels] {};
        float out[syd::Resampler::kMaxChannels] {};
        int64_t peakAt = -1;
        float peak = 0;
        for (int64_t k = 0; k < h + rs.latency() + 400; ++k)
        {
            while (rs.framesPushed() < rs.framesNeeded())
            {
                frame[0] = rs.framesPushed() == fe ? 1.0f : 0.0f;
                rs.push(frame);
            }
            rs.pull(out, 1u);
            if (out[0] > peak)
            {
                peak = out[0];
                peakAt = k;
            }
        }
        const double expected = double(h + rs.latency()) + (double(fe) - double(h) * framesPerSample) / framesPerSample;
        check(std::abs(double(peakAt) - expected) <= 0.5, "event timing", rs.hostRate(), double(peakAt) - expected);
    }
}
} // namespace

int main(int argc, char** argv)
{
    verbose = argc > 1 && std::strcmp(argv[1], "--verbose") == 0;

    std::printf("rate     L/M            taps latency  worst gain dB  worst residual dB  worst delay error\n");
    for (int rate : { 44100, 48000, 88200, 96000, 176400, 192000, 32000, 22050 })
    {
        syd::Resampler rs;
        rs.setup(rate, 2);
        const bool up = rate > kFs;
        double worstGain = 0, worstRes = -400, worstDelay = 0;
        for (double f : { 20.0, 100.0, 1000.0, 5000.0, 10000.0, 15000.0, 16000.0, 17000.0 })
        {
            if (!up && f > 0.39 * rate)
                continue;
            const Fit fit = measureSine(rs, f);
            if (verbose)
                std::printf("    %6d Hz  %8.0f Hz: gain %+.5f dB, residual %7.1f dB, delay error %+.2e\n", rate, f,
                            fit.gainDb, fit.residualDb, fit.delayError);
            if (std::abs(fit.gainDb) > std::abs(worstGain))
                worstGain = fit.gainDb;
            worstRes = std::max(worstRes, fit.residualDb);
            if (std::abs(fit.delayError) > std::abs(worstDelay))
                worstDelay = fit.delayError;
            check(std::abs(fit.gainDb) <= 0.05, "passband gain", rate, fit.gainDb);
            check(fit.residualDb <= -90.0, "image/alias residual", rate, fit.residualDb);
            check(std::abs(fit.delayError) <= 0.001, "latency", rate, fit.delayError);
        }
        char ratio[32];
        std::snprintf(ratio, sizeof ratio, "%lld/%lld", (long long) rs.ratioL(), (long long) rs.ratioM());
        std::printf("%-8d %-14s %4d %7d  %+13.5f  %17.1f  %+17.2e\n", rate, ratio, rs.taps(), rs.latency(), worstGain,
                    worstRes, worstDelay);

        // block size independence: one sample at a time against irregular host blocks
        const int64_t total = 20000;
        const auto a = runBlocks(rs, total, { 1 });
        const auto b = runBlocks(rs, total, { 512, 17, 1, 300, 4096, 63 });
        const auto c = runBlocks(rs, total, { 1024 });
        check(a == b && a == c, "block size independence", rate, 0);

        checkEventTiming(rs);
    }

    // speed: 14 channels (main + six stereo outputs) at 48 kHz
    {
        syd::Resampler rs;
        rs.setup(48000, 14);
        float frame[syd::Resampler::kMaxChannels] {};
        float out[syd::Resampler::kMaxChannels] {};
        const int seconds = 10;
        double sink = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (int64_t k = 0; k < int64_t(48000) * seconds; ++k)
        {
            while (rs.framesPushed() < rs.framesNeeded())
            {
                for (int c = 0; c < 14; ++c)
                    frame[c] = noise(rs.framesPushed(), c);
                rs.push(frame);
            }
            rs.pull(out, 0x3FFFu);
            sink += out[0];
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("speed: 14 channels at 48 kHz, %.2f %% of one core (checksum %.3g)\n", ms / (seconds * 10.0), sink);
    }

    std::printf(failures == 0 ? "all resampler checks passed\n" : "%d resampler checks failed\n", failures);
    return failures == 0 ? 0 : 1;
}
