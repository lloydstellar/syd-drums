// Tone models (docs/spec/tone-*.md): the spec's test expectations, the random-variation
// interface, and the normal-mode behaviour of decision 8 (hit-shaping parameters latched at the
// note start). The bit-exact comparison with the reference runs outside this repository.

#include "Check.h"
#include "Engine.h"
#include "Tables.h"
#include "ToneTables.h"

#include <algorithm>
#include <vector>

using namespace syd;

namespace
{
// Host list index of a wave code.
int wave(int code) { return waveIndexFromCode(code); }

// One channel playing tone only, the others silent.
Engine& toneOnly(Engine& e, int code)
{
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        e.setParam(ch, Param::Mix, 40);
        e.setParam(ch, Param::ToneWave, wave(code));
    }
    e.finishWaveSwitches();
    return e;
}

void run(Engine& e, long frames)
{
    FrameOutput o {};
    for (long f = 0; f < frames; ++f)
        e.renderFrame(o);
}

// Fixed random values, for the interface tests.
struct ConstRandom final : ToneRandom
{
    int32_t value = 0;
    long draws = 0;
    int32_t next(int) override
    {
        ++draws;
        return value;
    }
};

std::vector<int32_t> renderTone(Engine& e, int ch, long frames)
{
    std::vector<int32_t> out;
    FrameOutput o {};
    for (long f = 0; f < frames; ++f)
    {
        e.renderFrame(o);
        out.push_back(int32_t(e.tone(ch).lastOutput() >> 8));
    }
    return out;
}
} // namespace

TEST(tone_base_increments)
{
    const auto& T = ToneTables::get();
    CHECK(T.baseInc[0][0] == 14 && T.baseInc[0][120] == 450 && T.baseInc[0][138] == 757 && T.baseInc[0][255] == 22217,
          "semitone curve");
    CHECK(T.baseInc[2][0] == 567 && T.baseInc[2][64] == 1134, "C3 curve");
    CHECK(T.baseInc[1][120] == 600, "C1/C2 curve");
    CHECK(T.fmRatio[0] == 57 && T.fmRatio[38] == 512 && T.fmRatio[50] == 1024 && T.fmRatio[62] == 2048 && T.fmRatio[99] == 17358,
          "FM ratio");
    CHECK(T.detune[0] == 512 && T.detune[12] == 1024 && T.detune[35] == 3866 && T.detune[50] == 4096 && T.detune[64] == 4340
              && T.detune[99] == 32767,
          "analog detune");
    CHECK(T.shift[0] == -782 && T.shift[50] == 0 && T.shift[99] == 3192, "overtone shift");
    CHECK(T.stretch[0] == -5388 && T.stretch[99] == 4502, "stretch");
    CHECK(T.track[120] == 1384 && T.track[0] == 44 && T.track[255] == 28874, "key tracking");
}

// The "ref. inc" rows of tone-partials.md 9 and the increments of the other families.
TEST(tone_increment_chain)
{
    struct Case
    {
        int code, spectra, pitch;
        std::vector<int32_t> inc;
    };
    const std::vector<Case> cases = {
        { 1, 50, 120, { 450, 900, 1350, 1800, 2250, 2700, 3150, 3600, 4050, 4500, 4950, 5400, 5850, 6300, 6750, 7200 } },
        { 6, 50, 120, { 450, 601, 800, 1068, 1427, 1903, 2539, 3387, 4528, 6042, 8066, 10765, 14368, 19182, 25605, 32767 } },
        { 16, 50, 120, { 450, 882, 1764, 2244, 3142, 4753, 8532, 12047, 16629, 22087, 28366, 32767, 32767, 32767, 32767, 32767 } },
        { 18, 50, 120, { 450, 855, 1228, 2412, 3982, 7964, 10594, 17051, 24941, 29528, 32767, 32767, 32767, 32767 } },
        { 7, 50, 120, { 450, 648, 905, 972, 1004, 1220, 1571, 1629, 1922, 2142, 2534, 2570, 2786, 2822, 3092, 3191 } },
        { 19, 50, 120, { 450, 673, 747, 1029, 1044, 1140, 1158, 1328, 1459, 1680, 1844, 1865, 1896, 2237, 2278, 2350 } },
        { 39, 50, 120, { 450, 900, 1800, 3600, 5850, 8550, 11700, 15300, 19575, 24300 } },
        { 21, 50, 120, { 600, 808, 903, 1076, 1398, 1488 } },
        { 22, 50, 0, { 224, 351, 385, 540, 560, 760 } },
        { 35, 50, 120, { 450, 900 } },
        { 35, 0, 120, { 450, 213 } },
        { 35, 99, 120, { 450, 3705 } },
        { 34, 50, 0, { 567 } },
        { 34, 50, 64, { 1134 } },
    };
    for (const auto& c : cases)
    {
        Engine e(true);
        toneOnly(e, c.code);
        e.setParam(0, Param::ToneSpectra, c.spectra);
        e.setParam(0, Param::TonePitch, c.pitch);
        e.noteOn(0, 100);
        run(e, 200);
        bool ok = true;
        for (size_t k = 0; k < c.inc.size(); ++k)
            ok = ok && e.tone(0).increment(int(k)) == c.inc[k];
        CHECK(ok, "wave code %d Spectra %d Pitch %d: increment chain", c.code, c.spectra, c.pitch);
    }
}

TEST(tone_pitch_punch_and_bend)
{
    // PUP, Pitch 120, MIDI velocity 127: 886 for the first period, then 450 (tone-analog.md 9)
    Engine e(true);
    toneOnly(e, 23);
    e.setParam(0, Param::TonePunch, 4);
    e.noteOn(0, 127);
    FrameOutput o {};
    std::vector<int32_t> seen;
    for (long f = 0; f < 600; ++f)
    {
        e.renderFrame(o);
        if (seen.empty() || seen.back() != e.tone(0).increment(0))
            seen.push_back(e.tone(0).increment(0));
    }
    CHECK(seen.size() >= 3 && seen[1] == 886 && seen.back() == 450, "punched 886, then 450 (%zu steps)", seen.size());

    Engine b(true);
    toneOnly(b, 23);
    b.setParam(0, Param::ToneBend, 100);
    b.noteOn(0, 127);
    run(b, 40);
    CHECK(b.tone(0).increment(0) == 32767, "Bend 100 clamps at 32767");
}

// A1 at MIDI velocity 127 without punch peaks at 0.5 * 0.9922 of full scale (times G).
TEST(tone_a1_level)
{
    Engine e(true);
    toneOnly(e, 23);
    e.setParam(0, Param::Mix, 21); // G = 32767
    e.noteOn(0, 127);
    FrameOutput o {};
    int64_t peak = 0;
    for (long f = 0; f < 400; ++f)
    {
        e.renderFrame(o);
        const int64_t v = e.tone(0).lastOutput();
        peak = std::max(peak, v < 0 ? -v : v);
    }
    const double level = double(peak) / 2147483648.0;
    CHECK(level > 0.490 && level < 0.497, "A1 peak %.4f", level);
}

// Waves without random variation render the same whatever the generator says; the others draw a
// fixed number of values per hit (tone-common.md 11).
TEST(tone_random_interface)
{
    struct Case
    {
        int code;
        long draws;
        bool varies;
    };
    for (const Case c : { Case { 0, 1, false }, Case { 29, 2, false }, Case { 7, 15, true }, Case { 18, 13, true },
                          Case { 38, 9, true }, Case { 30, 2, true }, Case { 23, 0, false } })
    {
        std::vector<int32_t> out[2];
        long draws[2] {};
        for (int i = 0; i < 2; ++i)
        {
            Engine e(true);
            ConstRandom r;
            r.value = i == 0 ? 0 : -30000; // r1/r2 weights saturate upwards, so test a negative value
            e.setToneRandom(&r);
            toneOnly(e, c.code);
            e.setParam(0, Param::ToneDecay, 5);
            e.noteOn(0, 100);
            run(e, 60000); // decays fully: the second hit gets the full random depth
            r.draws = 0;
            e.noteOn(0, 100);
            out[i] = renderTone(e, 0, 3000);
            draws[i] = r.draws;
            e.setToneRandom(nullptr);
        }
        CHECK(draws[0] == c.draws && draws[1] == c.draws, "code %d: %ld draws per hit", c.code, draws[0]);
        CHECK((out[0] != out[1]) == c.varies, "code %d: random values %s the sound", c.code, c.varies ? "change" : "do not change");
    }

    // generator forced to 0: the open partials keep their strike amplitudes b_k (tone-partials.md 10)
    Engine e(true);
    ConstRandom r;
    e.setToneRandom(&r);
    toneOnly(e, 7);
    e.setParam(0, Param::ToneTimbre, 50);
    e.noteOn(0, 100);
    run(e, 100);
    bool same = true;
    for (int k = 0; k < 16; ++k)
        same = same && e.tone(0).bk.S[k] == bankWave(7).b[k];
    CHECK(same, "S_k = b_k");
    e.setToneRandom(nullptr);
}

// Normal mode latches the hit-shaping parameters at the note start (decision 8, parameters.md
// Read = hit); reference mode lets them act on the sounding note as the original does.
TEST(tone_normal_mode_latches_at_the_hit)
{
    for (const bool reference : { false, true })
    {
        Engine e(reference);
        RefClocks c;
        c.serialiseEvents = false;
        if (reference)
            e.setReferenceClocks(c);
        toneOnly(e, 23);
        e.setParam(0, Param::ToneDecayType, 1);
        e.setParam(0, Param::ToneDecay, 30);
        e.noteOn(0, 100);
        run(e, 2000);
        const uint32_t before = e.tone(0).an.Ddec;
        e.setParam(0, Param::ToneDecay, 5);
        e.setParam(0, Param::TonePitch, 60);
        run(e, 100);
        const uint32_t after = e.tone(0).an.Ddec;
        if (reference)
            CHECK(after != before && e.tone(0).increment(0) == ToneTables::get().baseInc[0][60], "reference mode: live");
        else
        {
            CHECK(after == before && e.tone(0).increment(0) == 450, "normal mode: unchanged until the next hit");
            e.noteOn(0, 100);
            run(e, 10);
            CHECK(e.tone(0).an.Ddec != before && e.tone(0).increment(0) == ToneTables::get().baseInc[0][60], "normal mode: next hit");
        }
    }
}

// Spectra and Timbre are live in normal mode too.
TEST(tone_normal_mode_live_spectra)
{
    Engine e(false);
    toneOnly(e, 35);
    e.noteOn(0, 100);
    run(e, 200);
    CHECK(e.tone(0).increment(1) == 900, "t1 osc 2 at 2x");
    e.setParam(0, Param::ToneSpectra, 99);
    run(e, 64);
    CHECK(e.tone(0).increment(1) == 3705, "t1 osc 2 follows Spectra at once (%d)", e.tone(0).increment(1));
}

// Normal mode on the 16-frame grid gives the same tone as reference mode. The wave stays at the
// INIT wave d1 and Pitch at its default: normal mode only switches the model and the pitch at the
// first hit (latched), reference mode at once, so free-running phases would differ before it.
TEST(tone_normal_on_grid_equals_reference)
{
    Engine normal(false), ref(true);
    RefClocks c;
    c.serialiseEvents = false;
    ref.setReferenceClocks(c);
    for (Engine* e : { &normal, &ref })
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            e->setParam(ch, Param::Mix, 40);
            e->setParam(ch, Param::TonePunch, ch);
            e->setParam(ch, Param::ToneBend, 20 + 12 * ch);
            e->setParam(ch, Param::ToneBendTime, 5 * ch);
            e->setParam(ch, Param::ToneDecay, 10 + 5 * ch);
            e->setParam(ch, Param::ToneDecayType, ch % 2);
            e->setParam(ch, Param::ToneDecLo, ch % 3 ? 0 : 20);
            e->setParam(ch, Param::ToneTimbre, 8 * ch);
            e->setParam(ch, Param::ToneTimbEnv, 9 * ch);
            e->setParam(ch, Param::ToneTimbDec, 7 * ch);
            e->setParam(ch, Param::ToneSpectra, 15 * ch);
        }
    FrameOutput o {};
    bool same = true;
    long firstBad = -1;
    for (long f = 0; f < 60000 && same; ++f)
    {
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            const long F = 24 + 16 * (31 * ch + 1) + 16 * 97 * ((f / 4400) % 4);
            if (f % 4400 == F % 4400 && f >= F % 4400)
                normal.noteOn(ch, 30 + 15 * ch);
            if ((f + 1) % 4400 == F % 4400)
                ref.noteOn(ch, 30 + 15 * ch);
        }
        normal.renderFrame(o);
        ref.renderFrame(o);
        for (int ch = 0; ch < kNumChannels; ++ch)
            if (normal.tone(ch).lastOutput() != ref.tone(ch).lastOutput())
            {
                same = false;
                firstBad = f;
            }
    }
    CHECK(same, "normal and reference tone differ from frame %ld", firstBad);
}

// Mute group choke: the choked channel's tone dies within a few tens of milliseconds.
TEST(tone_choke)
{
    Engine e(true);
    RefClocks c;
    c.serialiseEvents = false;
    e.setReferenceClocks(c);
    for (int code : { 23, 7, 21, 28, 38, 35 })
    {
        toneOnly(e, code);
        e.setParam(0, Param::ToneDecay, 50);
        e.setParam(0, Param::MuteGroup, 1);
        e.setParam(1, Param::MuteGroup, 1);
        e.noteOn(0, 120);
        run(e, 4000);
        e.noteOn(1, 120);
        run(e, 3000); // 79 ms
        int64_t peak = 0;
        FrameOutput o {};
        for (int f = 0; f < 500; ++f)
        {
            e.renderFrame(o);
            const int64_t v = e.tone(0).lastOutput();
            peak = std::max(peak, v < 0 ? -v : v);
        }
        CHECK(peak < (int64_t(1) << 22), "code %d: choked tone below -54 dB (%lld)", code, (long long)peak);
        e.setParam(0, Param::MuteGroup, 0);
        e.setParam(1, Param::MuteGroup, 0);
    }
}

namespace
{
int64_t peakOf(Engine& e, int ch, long frames)
{
    int64_t peak = 0;
    FrameOutput o {};
    for (long f = 0; f < frames; ++f)
    {
        e.renderFrame(o);
        const int64_t v = e.tone(ch).lastOutput();
        peak = std::max(peak, v < 0 ? -v : v);
    }
    return peak;
}
} // namespace

// Reference mode: a Wave write gives the old model the choke release at once and switches after
// 5 ticks of the wave clock (every fourth tick of the 749.94 Hz time base), so 4 to 5 clock
// periods later (tone-common.md 2.1). A hit in between still plays the old model.
TEST(tone_wave_switch_reference)
{
    for (const bool hitDuring : { false, true })
    {
        Engine e(true);
        RefClocks c;
        c.serialiseEvents = false;
        e.setReferenceClocks(c);
        toneOnly(e, 23);
        e.setParam(0, Param::ToneDecay, 50);
        e.noteOn(0, 120);
        run(e, 3000);
        const int64_t before = peakOf(e, 0, 200);
        e.setParam(0, Param::ToneWave, wave(7));
        CHECK(e.tone(0).switchPending() && e.tone(0).model() == ToneModel::A1 && e.tone(0).settings().code == 23,
              "the old wave stays selected while the switch is pending");
        CHECK(e.tone(0).an.Ddec == 0x00800000u && e.tone(0).an.Ecoef == 1024, "old model gets the choke release at once");
        FrameOutput o {};
        long switchedAt = -1;
        int64_t late = 0;
        for (long f = 0; f < 1100 && switchedAt < 0; ++f)
        {
            if (hitDuring && f == 300)
                e.noteOn(0, 100);
            e.renderFrame(o);
            if (hitDuring && f == 340)
                CHECK(e.tone(0).model() == ToneModel::A1 && e.tone(0).an.Ddec != 0x00800000u, "a hit during the switch strikes the old model");
            if (e.tone(0).model() != ToneModel::A1)
                switchedAt = f;
            else if (f > 700)
            {
                const int64_t v = e.tone(0).lastOutput();
                late = std::max(late, v < 0 ? -v : v);
            }
        }
        const double period = 4 * 13001 / 256.0;
        CHECK(switchedAt >= long(4 * period) - 2 && switchedAt <= long(5 * period) + 2, "switch after %ld frames", switchedAt);
        CHECK(e.tone(0).model() == ToneModel::Bank && e.tone(0).settings().code == 7 && !e.tone(0).switchPending(), "new wave selected");
        if (!hitDuring)
            CHECK(late * 100 < before, "old sound at least 40 dB down before the switch (%lld of %lld)", (long long)late, (long long)before);
    }

    // finishWaveSwitches completes a pending switch at once (program load)
    Engine e(true);
    e.setParam(0, Param::ToneWave, wave(21));
    CHECK(e.tone(0).model() == ToneModel::Bank, "pending");
    e.finishWaveSwitches();
    CHECK(e.tone(0).model() == ToneModel::Cymbal, "finished");
}

// Normal mode: a new wave fades the ringing note out the same way and switches after a fixed
// 1016 frames, or at the next hit, which always plays the wave that is set. Rewriting the same
// value does nothing, and edits during the fade keep the release.
TEST(tone_wave_switch_normal)
{
    Engine e(false);
    toneOnly(e, 23);
    e.setParam(0, Param::ToneDecay, 50);
    e.noteOn(0, 120);
    run(e, 3000);
    const uint32_t ringing = e.tone(0).an.Ddec;
    e.setParam(0, Param::ToneWave, wave(23));
    CHECK(!e.tone(0).switchPending() && e.tone(0).an.Ddec == ringing, "same value: no switch, no release");
    e.setParam(0, Param::ToneWave, wave(26));
    CHECK(e.tone(0).switchPending() && e.tone(0).an.Ddec == 0x00800000u, "new wave: release at once");
    run(e, 100);
    e.setParam(0, Param::ToneTimbre, 30);
    CHECK(e.tone(0).an.Ddec == 0x00800000u && e.tone(0).an.Ecoef == 1024, "an edit during the fade keeps the release");
    run(e, ToneChannel::kNormalSwitchFrames - 101);
    CHECK(e.tone(0).model() == ToneModel::A1, "still the old model one frame before the switch");
    run(e, 1);
    CHECK(e.tone(0).model() == ToneModel::A2 && !e.tone(0).switchPending(), "switched after %d frames", ToneChannel::kNormalSwitchFrames);

    // a hit during the fade switches at once
    e.setParam(0, Param::ToneWave, wave(7));
    run(e, 200);
    e.noteOn(0, 100);
    run(e, 1);
    CHECK(e.tone(0).model() == ToneModel::Bank && !e.tone(0).switchPending(), "hit: new wave at once");
}

// Every model keeps its own state while another one is selected; entry clears only the
// amplitudes and the timbre envelope (tone-common.md 2.1). A2 and A4 share no state.
TEST(tone_wave_entry_keeps_model_memory)
{
    ToneChannel t;
    ToneSettings s;
    s.code = 26; // A2
    s.timbre = 25;
    s.timbEnv = 40;
    s.decay = 40;
    t.set(s);
    t.finishWaveSwitch();
    XorShiftRandom rnd;
    t.trigger(30000, rnd, 0);
    for (int i = 0; i < 3000; ++i)
    {
        t.process();
        if (i % 2)
            t.tickF2();
        if (i % 16 == 8)
            t.tickF16();
        if (i % 32 == 16)
            t.tickF32();
    }
    s.code = 25; // A4
    t.set(s);
    const ToneChannel::Analog a2 = t.an;
    t.finishWaveSwitch();
    CHECK(t.model() == ToneModel::A4 && t.an.lp[0] == 0 && t.an.ph0 == 0, "A4 starts from its own (power-on) state");
    s.code = 26;
    t.set(s);
    t.finishWaveSwitch();
    bool kept = a2.ph0 == t.an.ph0 && a2.ph1 == t.an.ph1 && a2.peak == t.an.peak && a2.n == t.an.n;
    for (int i = 0; i < 4; ++i)
        kept = kept && a2.lp[i] == t.an.lp[i];
    CHECK(kept && a2.lp[0] != 0, "A2 comes back with its phases, filter states and block exponent");
    CHECK(t.an.P.v == 0 && t.an.D.v == 0 && t.an.e.v == 0, "A2 amplitudes and timbre envelope cleared");
}
