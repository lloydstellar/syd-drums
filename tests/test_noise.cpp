// Noise generator, noise filter, noise envelope and click (docs/spec/noise.md, envelopes.md,
// click.md). Bit-exactness against the original is checked outside this repository; these tests
// pin documented values and behaviour.

#include "Check.h"
#include "Click.h"
#include "Engine.h"
#include "Noise.h"
#include "Tables.h"

#include <cmath>
#include <vector>

using namespace syd;

TEST(noise_tables_match_spec_values)
{
    const Tables& t = Tables::get();
    CHECK(t.ratePeriod[0] == 1270 && t.ratePeriod[25] == 333 && t.ratePeriod[50] == 95, "Pd %d %d %d", t.ratePeriod[0],
          t.ratePeriod[25], t.ratePeriod[50]);
    CHECK(t.peakSmall[1] == 519 && t.peakSmall[2] == 4125 && t.peakSmall[3] == 8231 && t.peakSmall[4] == 11627, "E(1..4)");
    CHECK(t.expCoef[0] == 3500 && t.expCoef[720] == 3 && t.expCoef[721] == 2 && t.expCoef[1024] == 2, "K");
    CHECK(t.attackSlope[0] == 980612377, "AS[0]");
    // tau(0) = 2 ms, tau(50) = 8.000 s (envelopes.md 2.1)
    CHECK(std::abs(t.decayLen[0] / (kFs / 2) - 0.002) < 0.0001 && std::abs(t.decayLen[50] / (kFs / 2) - 8.0) < 0.001,
          "decay length ends %d %d", t.decayLen[0], t.decayLen[50]);
    CHECK(t.invSqrt[0] == 32767 && t.invSqrt[512] == 4064, "isq ends %d %d", t.invSqrt[0], t.invSqrt[512]);
    CHECK(std::abs(Tables::filterFreq(0) - 50) < 1e-9 && std::abs(Tables::filterFreq(511) - 17100) < 1e-6, "fc ends");
    bool mant = true;
    for (int i = 0; i < 512; ++i)
        mant = mant && t.poleMant[size_t(i)] >= 16384 && t.poleMant[size_t(i)] <= 32767;
    CHECK(mant, "pole mantissa in 16384..32767");
    CHECK(envPeakFactor(0) == 1 && envPeakFactor(4) == 11627, "E small via function");
    // E(n) follows 32768 * 10^(-1.8/n) for larger n (the Taylor slip only matters for small n)
    CHECK(std::abs(envPeakFactor(200) - 32768 * std::pow(10.0, -1.8 / 200)) < 3, "E(200) = %d", envPeakFactor(200));
}

TEST(noise_shared_streams_and_independent_option)
{
    NoiseSource n;
    bool same135 = true, same246 = true, differ12 = false, indepDiffer = true;
    for (int i = 0; i < 1000; ++i)
    {
        n.step();
        same135 = same135 && n.word(0, false) == n.word(2, false) && n.word(2, false) == n.word(4, false);
        same246 = same246 && n.word(1, false) == n.word(3, false) && n.word(3, false) == n.word(5, false);
        differ12 = differ12 || n.word(0, false) != n.word(1, false);
        indepDiffer = indepDiffer && n.word(0, true) != n.word(2, true);
    }
    CHECK(same135 && same246 && differ12, "shared stream groups");
    CHECK(indepDiffer, "independent streams differ");
    // the recurrence of noise.md 2.1 from state 0
    NoiseSource m;
    m.step();
    CHECK(m.state() == 907633515u && m.word(0, false) == int16_t(907633515u >> 16), "first step");
}

namespace
{
// Renders frames of a single noise channel driven like the engine does (reference timing).
struct NoiseRig
{
    NoiseChannel nc;
    NoiseSource src;
    uint16_t n = 0;

    int32_t frame()
    {
        src.step();
        const int32_t t = nc.process(src.word(0, false));
        ++n;
        if (n & 1)
            nc.tick();
        else if ((n & 31) == 16)
            nc.gateAndUpdate();
        else if ((n & 255) == 128)
            nc.renormUp();
        return t;
    }
};
} // namespace

TEST(envelope_attack_reaches_velocity_and_decays)
{
    NoiseRig r;
    r.nc.setNoiseWord(65534);
    NoiseEnvSettings s;
    s.attack = 10;
    s.decay = 10;
    r.nc.setEnvSettings(s, false);
    while ((r.n & 15) != 8)
        r.frame();
    r.nc.trigger(20000, false);
    int peakAt = -1, maxM = 0;
    for (int i = 0; i < 4000; ++i)
    {
        r.frame();
        const int m = r.nc.mantissa() >> r.nc.shift();
        if (m > maxM)
        {
            maxM = m;
            peakAt = i;
        }
    }
    CHECK(maxM == 20000, "envelope peak equals velocity: %d", maxM);
    // Attack 10 is about 31 ms (envelopes.md 2.3), the envelope ticks at F2
    CHECK(std::abs(peakAt / kFs - 0.031) < 0.004, "attack time %.4f s", peakAt / kFs);
    CHECK(r.nc.envState().thr == 0 && r.nc.shift() > 0, "decaying, renormalised (sh %d)", r.nc.shift());
}

TEST(envelope_retrigger_soft_adds_quarter)
{
    NoiseRig r;
    NoiseEnvSettings s;
    s.decay = 50;
    r.nc.setEnvSettings(s, false);
    r.nc.trigger(16000, false);
    for (int i = 0; i < 400; ++i)
        r.frame();
    const int m = r.nc.mantissa() >> r.nc.shift();
    r.nc.trigger(4000, false);
    CHECK(r.nc.envState().target == m + 1000 || r.nc.envState().target == r.nc.mantissa() + 1000, "soft re-hit target %d (m %d)",
          r.nc.envState().target, m);
    // an echo repeat during the attack leaves the envelope alone
    const auto before = r.nc.envState();
    r.nc.trigger(30000, true);
    CHECK(r.nc.envState().target == before.target && r.nc.envState().c == before.c, "echo ignored during attack");
}

TEST(envelope_choke_fades_within_3ms)
{
    NoiseRig r;
    NoiseEnvSettings s;
    s.decay = 50;
    r.nc.setEnvSettings(s, false);
    r.nc.trigger(32767, false);
    for (int i = 0; i < 2000; ++i)
        r.frame();
    r.nc.choke();
    int frames = 0;
    while (r.nc.mantissa() > 0 && frames < 1000)
    {
        r.frame();
        ++frames;
    }
    CHECK(frames / kFs < 0.003 && frames / kFs > 0.0015, "choke fade %.2f ms", 1000 * frames / kFs);
}

TEST(envelope_declo_weights)
{
    // envelopes.md 3: MIDI velocity 127 (32512) keeps about 2 % Dec Lo; at or below 0.25 Dec Lo
    // replaces Decay. The weights follow the attack target, which is v on a hit into silence.
    NoiseChannel nc;
    NoiseEnvSettings s;
    s.decLo = 10;
    nc.setEnvSettings(s, false);
    nc.trigger(32512, false);
    CHECK(nc.weightDecay() == 32088 && nc.weightDecLo() == 32767 - 32088, "w at 127: %d", nc.weightDecay());
    NoiseChannel quiet;
    quiet.setEnvSettings(s, false);
    quiet.trigger(8192, false);
    CHECK(quiet.weightDecay() == 0, "w at 0.25: %d", quiet.weightDecay());
}

TEST(click_pulse_lengths)
{
    // click.md 6.1: P1..P9 give pulses of 2N + 1 frames from an n = 8 (mod 16) start
    const int expect[9] = { 39, 31, 27, 23, 19, 15, 11, 7, 3 };
    for (int i = 0; i < 9; ++i)
    {
        Click c;
        c.set(9 + i, 50);
        c.trigger(32767);
        uint16_t n = 8;
        int len = 0;
        for (int f = 0; f < 100; ++f)
        {
            if (c.state().pulse != 0)
                ++len;
            c.process(0);
            ++n;
            if (n & 1)
                c.tickF2();
            else if ((n & 3) == 2)
                c.tickF4();
            else if ((n & 15) == 8)
                c.tickF16();
        }
        CHECK(len == expect[i], "P%d pulse %d frames", i + 1, len);
    }
}

TEST(click_filter_words)
{
    Click c;
    c.set(0, 50); // n1: low-pass 1100 Hz, a1 = 27330, N1 = 5438
    CHECK(c.a1() == 27330 && c.b1() == 5438 && c.b0() == 0, "n1 %d %d %d", c.a1(), c.b1(), c.b0());
    // level 50 folds lvl = qmul(qsq(32767), TL) into the numerator (click.md 2.2)
    const int32_t full = fx::qmul(fx::qsq(32767), 32767);
    c.set(25, 50); // PH8: b = 30417 by design
    CHECK(c.b0() == fx::qmul(30417, full) && c.b1() == fx::qmul(-30417, full), "PH8 %d", c.b0());
    c.set(28, 50); // C2: TL 16384, flat
    CHECK(c.b0() == fx::qmul(32767, fx::qmul(fx::qsq(32767), 16384)) && c.a1() == 0, "C2 %d", c.b0());
}
