// Channel tail, output stage and multi-out (docs/spec/effects-and-output.md). Bit-exactness
// against the original is checked outside this repository; these tests pin the documented values
// and behaviour so later changes cannot drift from them silently.

#include "Check.h"
#include "Engine.h"
#include "Tables.h"
#include "Tail.h"

#include <cmath>
#include <numbers>
#include <random>
#include <vector>

using namespace syd;
using fx::Acc;

namespace
{
double db(double ratio) { return 20 * std::log10(ratio); }

// RMS of an EQ's output for a sine at frequency f, after the transient has settled.
double eqSineRms(int freq, int gain, double f)
{
    ChannelEq eq;
    eq.set(freq, gain);
    double sum = 0;
    const int settle = 20000, n = 40000;
    for (int i = 0; i < settle + n; ++i)
    {
        const Acc x = Acc(std::lround(0.05 * 2147483648.0 * std::sin(2 * std::numbers::pi * f * i / kFs)));
        const double y = double(eq.process(x)) / 2147483648.0;
        if (i >= settle)
            sum += y * y;
    }
    return std::sqrt(sum / n);
}
} // namespace

TEST(tail_tables_match_spec_values)
{
    const Tables& t = Tables::get();
    CHECK(t.sine[0] == 0 && t.sine[512] == 32767 && t.sine[1024] == 0 && t.sine[1536] == -32767 && t.sine[2048] == 0,
          "sine landmarks");
    CHECK(t.drive[1] == 1322 && t.drive[50] == 32459, "drive ends %d %d", t.drive[1], t.drive[50]);
    CHECK(t.makeup[1] == 32767 && t.makeup[2] == 23952, "makeup start %d", t.makeup[2]);
    bool settled = true;
    for (int a = 42; a <= 50; ++a)
        settled = settled && t.makeup[size_t(a)] == 7336;
    CHECK(settled, "makeup settles at 7336 from 42");
    CHECK(t.ringInc[1] == 2 && t.ringInc[2] == 3 && t.ringInc[3] == 4 && t.ringInc[4] == 6 && t.ringInc[49] == 3192
              && t.ringInc[50] == 3600,
          "ring increments");
    CHECK(t.holdRate[1] == 31479 && t.holdRate[10] == 21071 && t.holdRate[25] == 8400 && t.holdRate[40] == 1572
              && t.holdRate[50] == 267,
          "hold rates %d %d %d %d %d", t.holdRate[1], t.holdRate[10], t.holdRate[25], t.holdRate[40], t.holdRate[50]);

    int maxK = 0;
    for (int k = 0; k <= 256; ++k)
        if (t.shaper[size_t(k)] > t.shaper[size_t(maxK)])
            maxK = k;
    CHECK(t.shaper[0] == -32768 && t.shaper[128] == 0 && t.shaper[256] == 10240, "shaper landmarks");
    CHECK(maxK == 251 && t.shaper[251] == 10451, "shaper maximum %d at %d", t.shaper[size_t(maxK)], maxK);

    CHECK(t.eqK[0] == -3856 && t.eqK[24] == 0 && t.eqK[48] == 15300, "EQ band weight");
    CHECK(t.eqD[24] == 8231 && t.eqD[0] == 8231, "EQ flat gain");
    CHECK(std::abs(Tables::eqFreqLo(0) - 49.4) < 0.05 && std::abs(Tables::eqFreqLo(50) - 11850) < 10, "EQ range");
}

TEST(tail_mix_law)
{
    CHECK(mix::toneGain(20) == 32766, "Mix 20 tone gain");
    CHECK(mix::toneGain(21) == 32767 && mix::toneGain(40) == 32767, "tone full above 20");
    CHECK(mix::toneGain(0) == 0, "noise only");
    CHECK(std::abs(db(mix::toneGain(10) / 32768.0) + 12.0) < 0.1, "Mix 10 is about -12 dB");
    CHECK(mix::noiseWord(20, FilterType::LP24) == 65534, "two-section types take the linear word");
    CHECK(mix::noiseWord(20, FilterType::LP12) == 2 * 32766, "one-section types square it");
    CHECK(mix::noiseWord(40, FilterType::BP12) == 0, "tone only");
    CHECK(mix::noiseWord(30, FilterType::HP12) == 2 * fx::qsq(16380), "Mix 30, HP12");
}

TEST(tail_sum_and_click)
{
    // (tone + (t << 16) >> sh) >> 2, no rounding
    CHECK(tailSum(Acc(1000) << 16, 8, 0) == (Acc(1008) << 16) >> 2, "plain sum");
    CHECK(tailSum(0, -32768, 16) == -8192, "shift by 16");
    CHECK(tailSum(fx::kAccMax, 32767, 0) == fx::kAccMax >> 2, "saturating sum");
    CHECK(clickInsert(0, 100) == Acc(100) << 16, "click enters at word scale");
    CHECK(clickInsert(Acc(32767) << 16, 100) == ((Acc(32767) << 16) | 0), "EQ input word saturates its high half");
}

TEST(tail_distortion_bypass_and_rates)
{
    std::mt19937_64 rng(3);
    Distortion d;
    for (int type = 0; type < 3; ++type)
    {
        d.set(0, DistType(type));
        bool same = true;
        for (int i = 0; i < 1000; ++i)
        {
            const Acc x = fx::sat40(Acc(rng()) >> 24);
            same = same && d.process(x) == x;
        }
        CHECK(same, "amount 0 is a bypass for type %d", type);
    }

    // S&H: over 65536 frames the phase makes exactly R turns, so R samples are taken.
    Distortion sh;
    sh.set(25, DistType::SampleHold);
    int samples = 0;
    Acc prev = 1;
    for (int i = 0; i < 65536; ++i)
    {
        const Acc x = Acc(i + 1) << 16; // a ramp, so a sampled frame is recognisable
        const Acc y = sh.process(x);
        if (y == x && y != prev)
            ++samples;
        prev = y;
    }
    CHECK(samples == 8400, "S&H samples %d", samples);

    // Ring: the output is x * (0.5 + sin); at phase 0 the sine is 0.
    Distortion ring;
    ring.set(50, DistType::Ring);
    const Acc x = Acc(1) << 28;
    CHECK(ring.process(x) == x / 2, "ring at phase 0");
    double maxGain = 0, minGain = 0;
    for (int i = 0; i < 2000; ++i)
    {
        const double g = double(ring.process(x)) / double(x);
        maxGain = std::max(maxGain, g);
        minGain = std::min(minGain, g);
    }
    CHECK(std::abs(maxGain - 1.5) < 0.01 && std::abs(minGain + 0.5) < 0.01, "ring gain %f..%f", minGain, maxGain);
}

TEST(tail_drive_small_signal_gain)
{
    // Small-signal gain 16 * drive * slope * makeup / 32768^2 (3.1): 1.01 at a = 1, 5.56 at a = 50.
    const double expect[][2] = { { 1, 1.01 }, { 10, 1.54 }, { 20, 3.11 }, { 50, 5.56 } };
    for (auto& e : expect)
    {
        Distortion d;
        d.set(int(e[0]), DistType::Drive);
        const Acc x = Acc(1) << 18; // inside the segment next to 0 even at a = 50
        const double g = double(d.process(x)) / double(x);
        CHECK(std::abs(g / e[1] - 1) < 0.02, "a = %d: gain %f, spec %f", int(e[0]), g, e[1]);
    }
}

TEST(tail_eq_response)
{
    // Flat setting: a constant -12.00 dB, exactly dmul(8231, X).
    ChannelEq flat;
    flat.set(25, 24);
    std::mt19937_64 rng(5);
    bool exact = true;
    for (int i = 0; i < 1000; ++i)
    {
        const Acc x = Acc(int32_t(uint32_t(rng())));
        exact = exact && flat.process(x) == fx::W(fx::dmul(8231, x));
    }
    CHECK(exact, "flat EQ is a plain gain");

    // Peak gain at f0 relative to flat: -24, -12, 0, +6, +12 dB at g = 0, 12, 24, 36, 48.
    const int f = 25;
    const double ref = eqSineRms(f, 24, Tables::eqFreqHi(f));
    const double expect[][2] = { { 0, -24.0 }, { 12, -12.0 }, { 36, 6.0 }, { 48, 12.0 } };
    for (auto& e : expect)
    {
        const int g = int(e[0]);
        const double f0 = g <= 17 ? Tables::eqFreqLo(f) : Tables::eqFreqHi(f);
        const double rel = db(eqSineRms(f, g, f0) / ref);
        CHECK(std::abs(rel - e[1]) < 0.2, "g = %d: %f dB, spec %f", g, rel, e[1]);
    }
    // A boost lowers the rest of the band: +24 dB is -12 dB far from f0.
    const double far = db(eqSineRms(25, 48, 60.0) / eqSineRms(25, 24, 60.0));
    CHECK(far < -10.5 && far > -12.5, "+24 dB setting far from f0: %f dB", far);
}

TEST(output_gain_law)
{
    OutputStage o;
    o.setMaster(127);
    o.setPan(0, 20);
    o.setLevel(0, 25);
    CHECK(std::abs(db(o.targetL(0) / 32768.0) + 12.05) < 0.02, "level 25: %f dB", db(o.targetL(0) / 32768.0));
    CHECK(o.targetL(0) == o.targetR(0), "no centre dip");
    o.setLevel(0, 50);
    o.setPan(0, 0);
    CHECK(o.targetL(0) > 32700 && o.targetR(0) == 0, "hard left");
    o.setPan(0, 40);
    CHECK(o.targetL(0) == 0 && o.targetR(0) > 32700, "hard right");
    o.setMuted(0, true);
    CHECK(o.targetL(0) == 0 && o.targetR(0) == 0, "mute");
}

TEST(output_smoothers)
{
    // Syd Drums: reaches the target exactly. Reference: stops at T - 255 when rising.
    for (bool ref : { false, true })
    {
        OutputStage o(ref);
        o.setMaster(127);
        o.setPan(0, 20);
        o.setLevel(0, 50);
        const int32_t t = o.targetL(0);
        for (int i = 0; i < 20000; ++i)
            o.tickSmoothers();
        CHECK(o.gainL(0) == (ref ? t - 255 : t), "%s rising: %d, target %d", ref ? "reference" : "fixed", o.gainL(0), t);
        o.setLevel(0, 10);
        for (int i = 0; i < 20000; ++i)
            o.tickSmoothers();
        CHECK(o.gainL(0) == o.targetL(0), "%s falling: %d, target %d", ref ? "reference" : "fixed", o.gainL(0), o.targetL(0));
    }
    // Level 1..4 are silent with the reference smoother (rising from 0), audible without.
    OutputStage r(true), f(false);
    for (auto* o : { &r, &f })
    {
        o->setMaster(127);
        o->setPan(0, 20);
        o->setLevel(0, 4);
        for (int i = 0; i < 20000; ++i)
            o->tickSmoothers();
    }
    CHECK(r.gainL(0) == 0 && f.gainL(0) > 0, "level 4: reference %d, fixed %d", r.gainL(0), f.gainL(0));
}

TEST(engine_gain_staging_and_latency)
{
    // EQ flat, no distortion, level 50, pan centre, master 127: out = 0.5024 * (tone + noise).
    Engine e;
    TailInput in[kNumChannels] {};
    FrameOutput out {};
    for (int i = 0; i < 20000; ++i)
        e.renderFrame(out); // let the gains rise from 0
    in[0].tone = Acc(1) << 29; // 0.25
    e.renderFrame(out, in);
    CHECK(out[0][0] == 0, "one frame of latency");
    e.renderFrame(out, in);
    const double g = out[0][0] / 2147483648.0 / 0.25;
    CHECK(std::abs(g - 0.5024) < 0.001, "tone gain %f", g);

    // The click enters at four times the tone scale: 2.0095 * click.
    Engine e2;
    for (int i = 0; i < 20000; ++i)
        e2.renderFrame(out);
    TailInput c[kNumChannels] {};
    c[0].click = 4096; // 0.125
    e2.renderFrame(out, c);
    e2.renderFrame(out, c);
    CHECK(std::abs(out[0][0] / 2147483648.0 / 0.125 - 2.0095) < 0.002, "click gain %f", out[0][0] / 2147483648.0 / 0.125);

    // Clipping: the high half sticks at full scale.
    for (auto& x : in)
        x.tone = fx::kAccMax;
    e.renderFrame(out, in);
    e.renderFrame(out, in);
    CHECK((out[0][0] >> 16) == 32767, "clipped output %08x", unsigned(out[0][0]));
}

TEST(engine_multi_out)
{
    auto run = [](Engine& e, int frames, FrameOutput& out) {
        TailInput in[kNumChannels] {};
        for (int c = 0; c < kNumChannels; ++c)
            in[c].tone = Acc(c + 1) << 24;
        for (int i = 0; i < frames; ++i)
            e.renderFrame(out, in);
    };
    FrameOutput all {}, routed {}, solo2 {};
    Engine a, b, s;
    b.setOutput(1, 3); // channel 2 to OUT 3
    for (int c = 0; c < kNumChannels; ++c)
        if (c != 1)
            s.setMute(c, true);
    run(a, 20000, all);
    run(b, 20000, routed);
    run(s, 20000, solo2);
    CHECK(routed[3][0] == solo2[0][0] && routed[3][1] == solo2[0][1], "OUT 3 carries channel 2 alone");
    CHECK(routed[0][0] < all[0][0] && routed[0][0] > 0, "channel 2 left the main mix");
    bool emptyBuses = true;
    for (int bus : { 1, 2, 4, 5, 6 })
        emptyBuses = emptyBuses && routed[size_t(bus)][0] == 0 && all[size_t(bus)][0] == 0;
    CHECK(emptyBuses, "unused buses are silent");

    Engine d;
    d.setOutput(1, 3);
    d.setBusEnabled(3, false);
    FrameOutput disabled {};
    run(d, 20000, disabled);
    CHECK(disabled[0][0] == all[0][0] && disabled[3][0] == 0, "a disabled bus falls back to MAIN");

    // Solo: channels without Solo count as muted.
    Engine so;
    so.setSolo(1, true);
    FrameOutput soloed {};
    run(so, 20000, soloed);
    CHECK(soloed[0][0] == solo2[0][0], "solo");
}
