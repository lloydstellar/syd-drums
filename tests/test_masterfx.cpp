// Master effects (docs/spec/master-fx.md): the half-band filters, the bypass, block-size
// independence and what each of the four controls does to test signals.

#include "Check.h"
#include "MasterFx.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>
#include <random>
#include <vector>

using namespace syd;

namespace
{
constexpr double kRate = 48000.0;

double db(double ratio) { return 20 * std::log10(std::max(ratio, 1e-30)); }

// Amplitude of frequency f (cycles per sample) in x[from..], by correlation.
double amplitudeAt(const std::vector<float>& x, double f, size_t from)
{
    double re = 0, im = 0;
    for (size_t i = from; i < x.size(); ++i)
    {
        re += x[i] * std::cos(2 * std::numbers::pi * f * double(i));
        im += x[i] * std::sin(2 * std::numbers::pi * f * double(i));
    }
    return 2 * std::hypot(re, im) / double(x.size() - from);
}

std::vector<float> sine(double hz, float amp, int n, double rate = kRate)
{
    std::vector<float> v(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        v[size_t(i)] = amp * float(std::sin(2 * std::numbers::pi * hz * i / rate));
    return v;
}

// Hits of decaying noise above 100 Hz, every 0.5 s: a stand-in for a drum loop.
std::vector<float> hits(int n, float amp = 0.7f, double decayS = 0.12)
{
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    std::vector<float> v(static_cast<size_t>(n));
    const int period = int(kRate / 2);
    for (int i = 0; i < n; ++i)
    {
        const double t = double(i % period) / kRate;
        v[size_t(i)] = amp * float(std::exp(-t / decayS)) * u(rng);
    }
    return v;
}

struct Stereo
{
    std::vector<float> l, r;
};

Stereo run(MasterFx::Settings s, const std::vector<float>& in, int block = 512, double rate = kRate)
{
    MasterFx fx;
    fx.prepare(rate);
    fx.set(s);
    Stereo out { in, in };
    for (size_t at = 0; at < in.size(); at += size_t(block))
    {
        const int n = int(std::min(in.size() - at, size_t(block)));
        fx.process(out.l.data() + at, out.r.data() + at, n);
    }
    return out;
}

double rms(const std::vector<float>& x, size_t from, size_t to)
{
    double s = 0;
    for (size_t i = from; i < to; ++i)
        s += double(x[i]) * x[i];
    return std::sqrt(s / double(to - from));
}

double peak(const std::vector<float>& x, size_t from, size_t to)
{
    double p = 0;
    for (size_t i = from; i < to; ++i)
        p = std::max(p, double(std::abs(x[i])));
    return p;
}
} // namespace

TEST(halfband_coefficients)
{
    HalfBand h;
    h.design(10, 0.04);
    for (int i = 0; i < h.count(); ++i)
    {
        CHECK(h.coef(i) > 0 && h.coef(i) < 1, "coef %d = %f", i, h.coef(i));
        if (i > 0)
            CHECK(h.coef(i) > h.coef(i - 1), "coefficients rise");
    }
}

TEST(halfband_passband_and_images)
{
    // up then down: flat in the pass band
    for (double f : { 0.01, 0.1, 0.2, 0.3, 0.4, 0.44 })
    {
        HalfBand up, down;
        up.design(10, 0.04);
        down.design(10, 0.04);
        std::vector<float> out;
        const int n = 20000;
        for (int i = 0; i < n; ++i)
        {
            float a, b;
            up.up(float(std::sin(2 * std::numbers::pi * f * i)), a, b);
            out.push_back(down.down(a, b));
        }
        const double g = db(amplitudeAt(out, f, 4000));
        CHECK(std::abs(g) < 0.05, "pass band gain at %.2f fs: %.3f dB", f, g);
    }
    // upsampling a tone at f leaves an image at 1 - f (in low-rate cycles), far down
    for (double f : { 0.1, 0.3, 0.45 })
    {
        HalfBand up;
        up.design(10, 0.04);
        std::vector<float> hi;
        const int n = 20000;
        for (int i = 0; i < n; ++i)
        {
            float a, b;
            up.up(float(std::sin(2 * std::numbers::pi * f * i)), a, b);
            hi.push_back(a);
            hi.push_back(b);
        }
        const double wanted = amplitudeAt(hi, f / 2, 8000), image = amplitudeAt(hi, (1 - f) / 2, 8000);
        CHECK(db(image / wanted) < (f < 0.44 ? -90 : -60), "image of %.2f fs at %.1f dB", f, db(image / wanted));
    }
}

TEST(masterfx_off_is_bit_exact)
{
    const auto in = hits(48000);
    const auto out = run({}, in);
    CHECK(std::memcmp(out.l.data(), in.data(), in.size() * sizeof(float)) == 0, "all off leaves the signal untouched");
    MasterFx fx;
    fx.prepare(kRate);
    CHECK(!fx.active(), "inactive by default");
}

TEST(masterfx_fades_out_to_bypass)
{
    auto in = hits(96000);
    MasterFx fx;
    fx.prepare(kRate);
    fx.set({ 0.5f, 0.5f, 0.5f, 0.5f });
    auto l = in, r = in;
    fx.process(l.data(), r.data(), 48000);
    CHECK(fx.active(), "active while on");
    fx.set({});
    fx.process(l.data() + 48000, r.data() + 48000, 2000); // the 20 ms fade (960 samples) ends inside
    CHECK(!fx.active(), "bypassed after the fade-out");
    // after the fade the signal passes untouched
    auto rest = std::vector<float>(in.begin() + 50000, in.end());
    auto restR = rest;
    fx.process(rest.data(), restR.data(), int(rest.size()));
    CHECK(std::memcmp(rest.data(), in.data() + 50000, rest.size() * sizeof(float)) == 0, "untouched after the fade-out");
}

TEST(masterfx_block_size_independent)
{
    const auto in = hits(60000);
    const MasterFx::Settings s { 0.6f, 0.4f, 0.7f, -0.5f };
    const auto a = run(s, in, 1), b = run(s, in, 64), c = run(s, in, 4097);
    CHECK(std::memcmp(a.l.data(), b.l.data(), in.size() * sizeof(float)) == 0, "block 1 vs 64");
    CHECK(std::memcmp(a.l.data(), c.l.data(), in.size() * sizeof(float)) == 0, "block 1 vs 4097");
}

TEST(masterfx_no_click_when_switched_on)
{
    // a low sine: switching an effect on must not jump
    const auto in = sine(80, 0.5f, 24000);
    for (const MasterFx::Settings s : { MasterFx::Settings { 0.01f, 0, 0, 0 }, MasterFx::Settings { 0, 0.01f, 0, 0 },
                                        MasterFx::Settings { 0, 0, 0.01f, 0 }, MasterFx::Settings { 0, 0, 0, 0.01f } })
    {
        const auto out = run(s, in);
        double jump = 0;
        for (size_t i = 1; i < out.l.size(); ++i)
            jump = std::max(jump, double(std::abs(out.l[i] - out.l[i - 1])));
        const double sineStep = 0.5 * 2 * std::numbers::pi * 80 / kRate; // 0.0052
        CHECK(jump < 1.5 * sineStep, "largest step %.5f (the sine's own: %.5f)", jump, sineStep);
    }
}

TEST(masterfx_extremes_stay_finite_and_bounded)
{
    std::mt19937 rng(3);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    std::vector<float> in(48000);
    for (auto& v : in)
        v = u(rng);
    for (const MasterFx::Settings s : { MasterFx::Settings { 1, 1, 1, 1 }, MasterFx::Settings { 1, 1, 1, -1 },
                                        MasterFx::Settings { 0, 0, 0, 1 } })
        for (double rate : { 44100.0, 96000.0, 192000.0 })
        {
            const auto out = run(s, in, 512, rate);
            bool finite = true;
            for (float v : out.l)
                finite = finite && std::isfinite(v);
            CHECK(finite, "finite at %.0f Hz", rate);
            CHECK(peak(out.l, 0, out.l.size()) < 4.0, "peak %.2f at %.0f Hz", peak(out.l, 0, out.l.size()), rate);
        }
}

TEST(masterfx_compressor_evens_the_hits)
{
    // loud and quiet hits in turn: the compressor brings the quiet ones closer
    auto in = hits(96000, 0.8f);
    for (size_t i = 24000; i < 48000; ++i)
        in[i] *= 0.1f;
    for (size_t i = 72000; i < 96000; ++i)
        in[i] *= 0.1f;
    const auto out = run({ 1.0f, 0, 0, 0 }, in);
    const double before = db(peak(in, 48000, 72000) / peak(in, 72000, 96000));
    const double after = db(peak(out.l, 48000, 72000) / peak(out.l, 72000, 96000));
    CHECK(after < before - 6, "loud vs quiet hit: %.1f dB before, %.1f dB after", before, after);
    const double gainQuiet = db(rms(out.l, 72000, 96000) / rms(in, 72000, 96000));
    CHECK(gainQuiet > 3, "makeup gain lifts the quiet hits (%.1f dB)", gainQuiet);
}

TEST(masterfx_drive_adds_harmonics)
{
    const auto in = sine(200, 0.5f, 48000);
    const auto out = run({ 0, 0.7f, 0, 0 }, in);
    const double f = 200 / kRate;
    const double fund = amplitudeAt(out.l, f, 8000);
    const double h2 = amplitudeAt(out.l, 2 * f, 8000), h3 = amplitudeAt(out.l, 3 * f, 8000);
    CHECK(db(h3 / fund) > -30, "third harmonic %.1f dB", db(h3 / fund));
    CHECK(db(h2 / fund) > -50, "second harmonic from the asymmetry %.1f dB", db(h2 / fund));
    CHECK(std::abs(db(fund / 0.5)) < 3, "a -6 dB tone keeps about its level (%.1f dB)", db(fund / 0.5));
    // no aliasing worth hearing: a 7 kHz tone driven hard, nothing far from its harmonics
    const auto hi = run({ 0, 1.0f, 0, 0 }, sine(7000, 0.5f, 48000));
    const double alias = amplitudeAt(hi.l, (48000 - 5 * 7000) / kRate, 8000); // 5th harmonic folded to 13 kHz
    CHECK(db(alias / 0.5) < -60, "folded 5th harmonic at %.1f dB", db(alias / 0.5));
}

TEST(masterfx_crunch_works_above_the_split)
{
    // a 100 Hz tone passes almost unchanged; a 2 kHz tone gets harmonics
    const auto low = run({ 0, 0, 1.0f, 0 }, sine(100, 0.5f, 48000));
    CHECK(std::abs(db(amplitudeAt(low.l, 100 / kRate, 8000) / 0.5)) < 1.0, "100 Hz level %.2f dB",
          db(amplitudeAt(low.l, 100 / kRate, 8000) / 0.5));
    CHECK(db(amplitudeAt(low.l, 300 / kRate, 8000) / 0.5) < -40, "100 Hz gets no third harmonic worth noting");
    const auto mid = run({ 0, 0, 0.6f, 0 }, sine(2000, 0.3f, 48000));
    CHECK(db(amplitudeAt(mid.l, 6000 / kRate, 8000) / 0.3) > -30, "2 kHz gets a third harmonic (%.1f dB)",
          db(amplitudeAt(mid.l, 6000 / kRate, 8000) / 0.3));
}

TEST(masterfx_transients_shape_attack_and_sustain)
{
    const auto in = hits(96000, 0.5f, 0.1);
    const auto up = run({ 0, 0, 0, 1.0f }, in), down = run({ 0, 0, 0, -1.0f }, in);
    // the hit at 0.5 s: attack = first 5 ms, sustain = 100..300 ms after it
    const size_t hit = 24000, attackEnd = hit + 240, tailFrom = hit + 4800, tailTo = hit + 14400;
    const double attackUp = db(rms(up.l, hit, attackEnd) / rms(in, hit, attackEnd));
    const double tailUp = db(rms(up.l, tailFrom, tailTo) / rms(in, tailFrom, tailTo));
    const double attackDown = db(rms(down.l, hit, attackEnd) / rms(in, hit, attackEnd));
    const double tailDown = db(rms(down.l, tailFrom, tailTo) / rms(in, tailFrom, tailTo));
    CHECK(attackUp > 2, "positive: attack up (%.1f dB)", attackUp);
    CHECK(tailUp > 2, "positive: sustain up (%.1f dB)", tailUp);
    CHECK(attackDown > -1.0, "negative: the attack stays (%.1f dB)", attackDown);
    CHECK(tailDown < -3, "negative: sustain down (%.1f dB)", tailDown);
}
