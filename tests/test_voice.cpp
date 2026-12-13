// Voice start, MIDI, velocity curves, echo and mute groups at engine level (docs/spec/voice.md,
// echo.md, README "Per-channel counters"). Normal mode has no reference to compare with, so its
// behaviour is pinned here: sample-accurate starts, simultaneous starts, the exact echo grid,
// sync to the host tempo, and that normal mode on the 16-frame grid equals reference mode.

#include "Check.h"
#include "Engine.h"
#include "Tables.h"

#include <cmath>
#include <vector>

using namespace syd;

namespace
{
struct Start
{
    long frame;
    int ch;
    int32_t vel;
    bool echo;
};

// Renders `frames` frames; `before(f)` runs before frame f. Returns all voice starts, with the
// index of the frame that follows each start's boundary.
template <typename F>
std::vector<Start> render(Engine& e, long frames, F before)
{
    std::vector<Start> out;
    FrameOutput o {};
    for (long f = 0; f < frames; ++f)
    {
        before(f);
        e.renderFrame(o);
        // normal mode starts at the boundary before frame f, reference mode after it
        const long at = e.referenceMode() ? f + 1 : f;
        for (auto& s : e.voiceStarts())
            out.push_back({ at, s.ch, s.vel, s.echo });
    }
    return out;
}

void quietKit(Engine& e)
{
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        e.setParam(ch, Param::ToneWave, 0);
        e.setParam(ch, Param::Mix, 0);
        e.setParam(ch, Param::NoiseDecay, 20);
    }
    e.finishWaveSwitches();
}
} // namespace

TEST(voice_normal_mode_starts_at_the_event_frame)
{
    Engine e(false);
    quietKit(e);
    for (int offset = 0; offset < 16; ++offset)
    {
        const long at = 1000 + offset;
        auto starts = render(e, 1100, [&](long f) {
            if (f == at) e.noteOn(2, 100);
        });
        CHECK(starts.size() == 1 && starts[0].frame == at && starts[0].ch == 2, "offset %d: start at %ld", offset,
              starts.empty() ? -1 : starts[0].frame);
        CHECK((e.channelCounter(2) & 15) == ((8 + 1100 - at) & 15), "counter moved to 8 mod 16 at the start");
    }
}

TEST(voice_simultaneous_notes_start_together)
{
    Engine normal(false), ref(true);
    for (Engine* e : { &normal, &ref })
    {
        quietKit(*e);
        auto starts = render(*e, 1000, [&](long f) {
            if (f == 100)
                for (int ch = 0; ch < kNumChannels; ++ch)
                    e->noteOn(ch, 90);
        });
        CHECK(starts.size() == 6, "six starts");
        const long spread = starts.empty() ? -1 : starts.back().frame - starts.front().frame;
        if (e == &normal)
            CHECK(spread == 0, "normal mode: all at once (spread %ld)", spread);
        else // one event per 1/1250 s: about 5 ms for six notes
            CHECK(spread > 140 && spread < 200, "reference mode: spread %ld frames", spread);
    }
}

// Normal mode with notes on the original's 16-frame grid gives the same channel state as
// reference mode (the smoother differs, so the output words are not compared).
TEST(voice_normal_on_grid_equals_reference)
{
    Engine normal(false), ref(true);
    RefClocks c;
    c.serialiseEvents = false;
    ref.setReferenceClocks(c);
    for (Engine* e : { &normal, &ref })
    {
        quietKit(*e);
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            e->setParam(ch, Param::NoiseFilterType, ch);
            e->setParam(ch, Param::NoiseAtkMode, 2 * ch);
            e->setParam(ch, Param::NoiseDecayType, ch % 3);
            e->setParam(ch, Param::ClickType, 6 * ch + 3);
            e->setParam(ch, Param::ClickLevel, 40);
            e->setParam(ch, Param::NoiseDecLo, ch % 2 ? 12 : 0);
        }
    }
    FrameOutput o {};
    bool same = true;
    long firstBad = -1;
    for (long f = 0; f < 40000 && same; ++f)
    {
        // a start at the boundary before frame F (F = 8 mod 16): normal mode gets the note
        // before frame F, reference mode before frame F - 1
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            const long F = 24 + 16 * (97 * ch + 1) + 16 * 211 * ((f / 3376) % 3);
            if (f % 3376 == F % 3376 && f >= F % 3376)
                normal.noteOn(ch, 30 + 15 * ch);
            if ((f + 1) % 3376 == F % 3376)
                ref.noteOn(ch, 30 + 15 * ch);
        }
        normal.renderFrame(o);
        ref.renderFrame(o);
        // compare what each frame computed (normal mode runs a boundary's task groups at the
        // start of the next frame, so its state words are one boundary behind after renderFrame)
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            const auto& a = normal.noise(ch);
            const auto& b = ref.noise(ch);
            if (a.vcaOut() != b.vcaOut() || a.tap() != b.tap()
                || normal.click(ch).output() != ref.click(ch).output())
            {
                same = false;
                firstBad = f;
            }
        }
    }
    CHECK(same, "normal and reference state differ from frame %ld", firstBad);
}

TEST(voice_short_click_pulse_independent_of_position)
{
    // README "Per-channel counters": without the counter move P9 would last 2 to 5 frames
    for (int offset = 0; offset < 16; ++offset)
    {
        Engine e(false);
        quietKit(e);
        e.setParam(0, Param::ClickType, 17); // P9
        e.setParam(0, Param::ClickLevel, 50);
        int len = 0;
        render(e, 400, [&](long f) {
            if (f == 200 + offset) e.noteOn(0, 127);
            if (e.click(0).state().pulse) ++len;
        });
        CHECK(len == 3, "offset %d: pulse %d frames", offset, len);
    }
}

TEST(voice_velocity_curves)
{
    Engine e(false);
    quietKit(e);
    // LIN is the MIDI path: v = vel * 256
    auto first = [&](int curve, int vel) {
        e.setVelocityCurve(0, curve);
        auto s = render(e, 1, [&](long) { e.noteOn(0, vel); });
        return s.empty() ? -1 : s[0].vel;
    };
    CHECK(first(0, 127) == 32512 && first(0, 1) == 256, "LIN");
    // every curve reaches full scale at v = 31744 (vel 124)
    for (int c = 1; c <= 5; ++c)
        CHECK(first(c, 124) == 32767 && first(c, 127) == 32767, "curve %d at the top", c);
    CHECK(first(4, 1) > 9800 && first(5, 1) > 19600, "offset curves keep a floor: %d %d", first(4, 1), first(5, 1));
    CHECK(first(3, 8) > first(1, 8), "LOG 3 lifts soft hits more than LOG 1");
}

TEST(voice_note_map_and_chromatic)
{
    Engine e(false);
    quietKit(e);
    auto hits = [&](auto fn) {
        auto s = render(e, 1, [&](long) { fn(); });
        std::vector<int> ch;
        for (auto& x : s) ch.push_back(x.ch);
        return ch;
    };
    CHECK((hits([&] { e.noteOnNote(36, 100, 10); }) == std::vector<int> { 0 }), "C1 -> channel 1");
    CHECK((hits([&] { e.noteOnNote(41, 100, 1); }) == std::vector<int> { 5 }), "F1 -> channel 6");
    CHECK(hits([&] { e.noteOnNote(40, 0, 1); }).empty(), "velocity 0 is a note-off");
    e.setMidiChannel(10);
    CHECK(hits([&] { e.noteOnNote(36, 100, 9); }).empty() && hits([&] { e.noteOnNote(36, 100, 10); }).size() == 1, "MIDI channel filter");
    e.setMidiChannel(0);
    e.setChromatic(2, true);
    e.setChromaticChannel(2, 5);
    auto c = hits([&] { e.noteOnNote(36, 100, 5); });
    CHECK(c == std::vector<int> { 2 } && e.pitchOffset(2) == -48, "chromatic channel claims MIDI channel 5 (offset %d)", e.pitchOffset(2));
    CHECK(hits([&] { e.noteOnNote(38, 100, 1); }).empty(), "a chromatic channel leaves the note map");
    e.setMidiNote(4, 50);
    CHECK((hits([&] { e.noteOnNote(50, 100, 1); }) == std::vector<int> { 4 }), "MIDI Note");
    e.setLearn(1, true);
    hits([&] { e.noteOnNote(60, 100, 1); });
    CHECK(e.midiNote(1) == 60 && !e.learnArmed(1), "learn");
    const uint32_t before = e.hitCount(3);
    e.noteOn(3, 64);
    CHECK(e.hitCount(3) == before + 1, "hit counter");
}

// A burst of note-ons in one frame never grows the engine's note list (no allocation on the audio
// thread): beyond the reserved 256 the rest of the burst is dropped.
TEST(voice_note_burst_does_not_allocate)
{
    Engine e(false);
    quietKit(e);
    FrameOutput out {};
    e.renderFrame(out);
    uint32_t before = 0;
    for (int ch = 0; ch < kNumChannels; ++ch)
        before += e.hitCount(ch);
    for (int i = 0; i < 1000; ++i)
        e.noteOn(i % kNumChannels, 1 + i % 127);
    uint32_t after = 0;
    for (int ch = 0; ch < kNumChannels; ++ch)
        after += e.hitCount(ch);
    e.renderFrame(out);
    CHECK(after - before == 256, "256 of 1000 note-ons in one frame are taken (%u)", after - before);
    CHECK(e.voiceStarts().size() == 256, "and start (%zu)", e.voiceStarts().size());
    for (int i = 0; i < 6; ++i)
        e.noteOn(i, 100);
    e.renderFrame(out);
    CHECK(e.voiceStarts().size() == 6, "the next frame takes notes again");
}

TEST(echo_normal_mode_exact_grid)
{
    Engine e(false);
    quietKit(e);
    e.setEchoSync(false);
    e.setEchoTempo(90); // 120 BPM: 19,042.97 frames per repeat
    e.setParam(1, Param::EchoFeedback, 24); // REP4
    e.setParam(1, Param::EchoAmount, 20);
    auto s = render(e, 90000, [&](long f) { if (f == 1234) e.noteOn(1, 100); });
    const double P = 60.0 * kFs / 120.0;
    bool grid = s.size() == 5;
    for (size_t k = 1; k < s.size(); ++k)
        grid = grid && s[k].echo && s[k].frame == 1234 + long(std::ceil(k * P)) && s[k].vel == fx::qmul(25600, 32767);
    CHECK(grid, "REP4 on the exact grid (%zu starts)", s.size());

    // feedback mode: each repeat is fb times the one before, until below 519
    Engine g(false);
    quietKit(g);
    g.setEchoSync(false);
    g.setEchoTempo(470); // 500 BPM
    g.setParam(0, Param::EchoFeedback, 10);
    g.setParam(0, Param::EchoAmount, 20);
    auto t = render(g, 200000, [&](long f) { if (f == 50) g.noteOn(0, 127); });
    const int32_t fb = Tables::get().echoFeedback[10];
    int32_t vel = fx::qmul(32512, fb);
    bool chain = t.size() > 3;
    for (size_t k = 1; k < t.size(); ++k)
    {
        chain = chain && t[k].vel == fx::qmul(vel, 32767);
        vel = int32_t((int64_t(fb) * vel) >> 15);
    }
    CHECK(chain && vel <= 519, "feedback chain of %zu repeats", t.size() - 1);
}

TEST(echo_sync_to_host_tempo)
{
    Engine e(false);
    quietKit(e);
    e.setEchoSync(true);
    e.setEchoDivision(5); // 1/8
    e.setHostTempo(150.0, true);
    e.setParam(0, Param::EchoFeedback, 21); // REP1
    e.setParam(0, Param::EchoAmount, 20);
    auto s = render(e, 20000, [&](long f) { if (f == 10) e.noteOn(0, 100); });
    const double P = 0.5 * 60.0 * kFs / 150.0;
    CHECK(s.size() == 2 && s[1].frame == 10 + long(std::ceil(P)), "1/8 at 150 BPM: repeat at %ld", s.size() > 1 ? s[1].frame : -1);
    // no host tempo: Echo Tempo with the division applied
    e.setHostTempo(0, false);
    e.setEchoTempo(70); // 100 BPM
    auto t = render(e, 20000, [&](long f) { if (f == 10) e.noteOn(0, 100); });
    const double Q = 0.5 * 60.0 * kFs / 100.0;
    CHECK(t.size() == 2 && t[1].frame == 10 + long(std::ceil(Q)), "no host tempo: repeat at %ld", t.size() > 1 ? t[1].frame : -1);
}

TEST(echo_reference_mode_tick_timing)
{
    Engine e(true);
    quietKit(e);
    RefClocks c;
    c.serialiseEvents = false;
    e.setReferenceClocks(c);
    e.setEchoTempo(90); // 120 BPM: floor(45000 / 120) = 375 ticks
    e.setParam(0, Param::EchoFeedback, 22); // REP2
    e.setParam(0, Param::EchoAmount, 20);
    auto s = render(e, 60000, [&](long f) { if (f == 0) e.noteOn(0, 100); });
    // the first repeat waits for the 400 Hz tick after 375 ticks of 749.94 Hz, then for the next
    // 16-frame start boundary
    const double due = 375 * 13001 / 256.0 + 8;
    CHECK(s.size() == 3 && s[1].frame >= due && s[1].frame < due + 95.3 + 16, "first repeat at %ld (due %.0f)",
          s.size() > 1 ? s[1].frame : -1, due);
}

TEST(mute_group_choke_and_echo_purge)
{
    Engine e(false);
    quietKit(e);
    for (int ch : { 0, 1 })
    {
        e.setParam(ch, Param::MuteGroup, 1);
        e.setParam(ch, Param::NoiseDecay, 50);
    }
    e.setEchoSync(false);
    e.setParam(0, Param::EchoFeedback, 29);
    e.setParam(0, Param::EchoAmount, 20);
    render(e, 2000, [&](long f) { if (f == 0) e.noteOn(0, 127); });
    CHECK(e.noise(0).mantissa() > 20000 && e.echoList().size() == 1, "channel 1 sounds, one record");
    // a soft hit (velocity 16) does not choke
    render(e, 10, [&](long f) { if (f == 0) e.noteOn(1, 16); });
    auto recordsOf = [&](int ch) {
        int n = 0;
        for (auto& r : e.echoList().records()) n += r.ch == ch ? 1 : 0;
        return n;
    };
    CHECK(recordsOf(0) == 1 && e.noise(0).envState().k != 1024, "velocity 16 does not choke");
    long fade = -1;
    render(e, 400, [&](long f) {
        if (f == 0) e.noteOn(1, 17);
        if (f > 0 && fade < 0 && e.noise(0).mantissa() <= 0) fade = f;
    });
    CHECK(fade > 0 && fade / kFs < 0.003, "choke fade %.2f ms", 1000 * fade / kFs);
    CHECK(recordsOf(0) == 0, "channel 1's records purged");

    // a group of one cancels the other channels' pending repeats and leaves them sounding
    Engine g(false);
    quietKit(g);
    g.setParam(3, Param::MuteGroup, 1);
    g.setParam(0, Param::EchoFeedback, 29);
    g.setParam(0, Param::EchoAmount, 20);
    g.setParam(0, Param::NoiseDecay, 50);
    render(g, 100, [&](long f) { if (f == 0) g.noteOn(0, 100); if (f == 50) g.noteOn(3, 100); });
    CHECK(g.echoList().size() == 1 && g.echoList().records().front().ch == 3 && g.noise(0).envState().k != 1024,
          "group of one: records of others cancelled, voices untouched");
}

TEST(echo_mode_change_purges_and_capacity)
{
    Engine e(false);
    quietKit(e);
    e.setParam(0, Param::EchoFeedback, 10);
    e.setParam(0, Param::EchoAmount, 20);
    render(e, 2, [&](long f) { if (f == 0) e.noteOn(0, 100); });
    e.setParam(0, Param::EchoFeedback, 12);
    CHECK(e.echoList().size() == 1, "change within feedback mode keeps the record");
    e.setParam(0, Param::EchoFeedback, 25);
    CHECK(e.echoList().size() == 0, "change to repeat mode purges");
    for (int i = 0; i < 300; ++i)
        render(e, 1, [&](long) { e.noteOn(0, 100); });
    CHECK(e.echoList().size() == 256, "capacity 256: %zu", e.echoList().size());
}

TEST(noise_independent_option_in_engine)
{
    Engine e(false);
    FrameOutput o {};
    e.renderFrame(o);
    CHECK(e.channelNoiseWord(0) == e.channelNoiseWord(2), "shared by default");
    e.setIndependentNoise(true);
    e.renderFrame(o);
    CHECK(e.channelNoiseWord(0) != e.channelNoiseWord(2), "independent");
    Engine r(true);
    r.setIndependentNoise(true);
    r.renderFrame(o);
    CHECK(r.channelNoiseWord(0) == r.channelNoiseWord(2), "reference mode always shares");
}
