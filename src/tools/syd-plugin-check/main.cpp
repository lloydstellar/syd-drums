// syd-plugin-check: the plugin processor in an offline host, without a DAW (PLAN phase 7).
//
//   syd-plugin-check            identity with the engine, features, kit loads, state, presets and
//                               real-time safety; part of ctest
//   syd-plugin-check --cpu      processBlock cost with six channels on the heaviest models
//   syd-plugin-check --ui-cpu [page [idle]]   editor cost in a window with meters and hit lights
//                               (run under xvfb-run -a)
//
// Identity: the plugin renders kits with MIDI hits at known host positions, at several host rates
// and block sizes; a plain syd::Engine renders the same kit and hits at the engine rate, and the
// same syd::Resampler converts it to the host rate. The two must be equal sample for sample.
//
// Real-time safety: malloc, calloc, realloc, free, the aligned allocators and pthread_mutex_lock
// are wrapped in this program. While the test runs processBlock, any call counts as a failure.
//
// Built twice: syd-plugin-check (Syd Drums) and syd-plugin-check-single (Syd Drums Single).

#include "MasterFx.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Presets.h"
#include "Resampler.h"
#include "UserBank.h"
#include "common/Platform.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <thread>

#if defined(__GLIBC__)
#include <pthread.h>
#include <time.h>
#define SYD_RT_HOOKS 1
#else
#define SYD_RT_HOOKS 0
#endif

// ---------------------------------------------------------------------------- real-time hooks
namespace rt
{
thread_local bool guard = false; // set around processBlock
std::atomic<long> allocs { 0 }, frees { 0 }, locks { 0 };

struct Scope
{
    Scope() { guard = true; }
    ~Scope() { guard = false; }
};
} // namespace rt

#if SYD_RT_HOOKS
extern "C"
{
void* __libc_malloc(size_t);
void* __libc_calloc(size_t, size_t);
void* __libc_realloc(void*, size_t);
void __libc_free(void*);
void* __libc_memalign(size_t, size_t);
int __pthread_mutex_lock(pthread_mutex_t*);
__asm__(".symver __pthread_mutex_lock,__pthread_mutex_lock@GLIBC_2.2.5");

void* malloc(size_t n)
{
    if (rt::guard)
        ++rt::allocs;
    return __libc_malloc(n);
}
void* calloc(size_t n, size_t s)
{
    if (rt::guard)
        ++rt::allocs;
    return __libc_calloc(n, s);
}
void* realloc(void* p, size_t n)
{
    if (rt::guard)
        ++rt::allocs;
    return __libc_realloc(p, n);
}
void free(void* p)
{
    if (rt::guard && p != nullptr)
        ++rt::frees;
    __libc_free(p);
}
void* aligned_alloc(size_t a, size_t n)
{
    if (rt::guard)
        ++rt::allocs;
    return __libc_memalign(a, n);
}
void* memalign(size_t a, size_t n)
{
    if (rt::guard)
        ++rt::allocs;
    return __libc_memalign(a, n);
}
int posix_memalign(void** out, size_t a, size_t n)
{
    if (rt::guard)
        ++rt::allocs;
    void* p = __libc_memalign(a, n);
    if (p == nullptr)
        return 12; // ENOMEM
    *out = p;
    return 0;
}
int pthread_mutex_lock(pthread_mutex_t* m)
{
    if (rt::guard)
        ++rt::locks;
    return __pthread_mutex_lock(m);
}
}
#endif

namespace
{
using PP = PluginProcessor;

int failures = 0;

void check(bool ok, const juce::String& what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (!ok)
        ++failures;
}

juce::String chId(int ch, const char* key)
{
    return PP::kSingle ? juce::String(key) : "c" + juce::String(ch + 1) + "_" + key;
}

void setParam(PP& p, const juce::String& id, int value)
{
    auto* param = p.params.getParameter(id);
    jassert(param != nullptr);
    param->setValueNotifyingHost(param->convertTo0to1(float(value)));
}

int getParam(PP& p, const juce::String& id)
{
    auto* param = p.params.getParameter(id);
    return juce::roundToInt(param->convertFrom0to1(param->getValue()));
}

struct TestPlayHead final : juce::AudioPlayHead
{
    double bpm = 0.0; // 0: the host gives no tempo
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        if (bpm > 0.0)
            p.setBpm(bpm);
        return p;
    }
};

// ------------------------------------------------------------------------------- the schedule
struct Hit
{
    int64_t pos; // host sample
    int note, velocity, midiChannel;
};

// A change made between two host blocks (message thread), with the same change for the engine.
struct Change
{
    int64_t pos;
    std::function<void(PP&)> plugin;
    std::function<void(syd::Engine&)> engine;
};

struct Run
{
    double rate = 48000.0;
    int64_t length = 0;
    std::vector<int> blocks { 512 }; // host block sizes, cycled
    std::vector<Hit> hits;
    std::vector<Change> changes;
    double bpm = 0.0;
    std::function<void(PP&)> setupPlugin;         // before prepareToPlay
    std::function<void(syd::Engine&)> setupEngine; // on the fresh engine, before frame 0
    std::vector<int> engineStartsFor;             // channels whose voice starts the engine run records
};

using Channels = std::vector<std::vector<float>>; // per output channel

// The plugin in a host: blocks of the given sizes, split where a change is due, so a change
// always lands on a block boundary (where the plugin applies it). Returns every output channel.
Channels renderPlugin(const Run& run, PP* existing = nullptr, bool guardRt = true)
{
    std::unique_ptr<PP> owned;
    PP* proc = existing;
    if (proc == nullptr)
    {
        owned = std::make_unique<PP>();
        proc = owned.get();
        proc->enableAllBuses();
    }
    TestPlayHead head;
    head.bpm = run.bpm;
    proc->setPlayHead(&head);
    if (run.setupPlugin)
        run.setupPlugin(*proc);
    int maxBlock = 1;
    for (int b : run.blocks)
        maxBlock = std::max(maxBlock, b);
    proc->prepareToPlay(run.rate, maxBlock);

    const int channels = proc->getTotalNumOutputChannels();
    Channels out(size_t(channels), std::vector<float>(size_t(run.length)));
    juce::AudioBuffer<float> buffer(channels, maxBlock);
    juce::MidiBuffer midi;
    midi.ensureSize(4096);
    int64_t pos = 0;
    size_t b = 0, nextChange = 0, nextHit = 0;
    while (pos < run.length)
    {
        while (nextChange < run.changes.size() && run.changes[nextChange].pos <= pos)
            run.changes[nextChange++].plugin(*proc);
        int n = int(std::min<int64_t>(run.blocks[b++ % run.blocks.size()], run.length - pos));
        if (nextChange < run.changes.size())
            n = int(std::min<int64_t>(n, run.changes[nextChange].pos - pos));
        buffer.setSize(channels, n, false, false, true);
        midi.clear();
        while (nextHit < run.hits.size() && run.hits[nextHit].pos < pos + n)
        {
            const auto& h = run.hits[nextHit++];
            midi.addEvent(juce::MidiMessage::noteOn(h.midiChannel, h.note, juce::uint8(h.velocity)), int(h.pos - pos));
        }
        {
            std::optional<rt::Scope> scope;
            if (guardRt)
                scope.emplace();
            proc->processBlock(buffer, midi);
        }
        for (int c = 0; c < channels; ++c)
            std::copy(buffer.getReadPointer(c), buffer.getReadPointer(c) + n, out[size_t(c)].begin() + pos);
        pos += n;
    }
    proc->setPlayHead(nullptr);
    return out;
}

// The kit straight into an engine, as syd-render loads a program: Wave and the rest, the velocity
// curves, the echo tempo, then the waves selected at once.
void loadKitIntoEngine(syd::Engine& e, const Kit& kit, int channels = PP::kChannels)
{
    for (int ch = 0; ch < channels; ++ch)
    {
        for (const auto& info : syd::paramTable())
            if (info.id != syd::Param::EchoBpm)
                e.setParam(ch, info.id, kit.channels[size_t(ch)][info.id]);
        e.setVelocityCurve(ch, kit.velocityCurve[size_t(ch)]);
    }
    e.setEchoTempo(kit.echoTempo);
    e.finishWaveSwitches();
}

// A kit change while playing: only the values that differ, as the plugin applies a change.
void changeKitInEngine(syd::Engine& e, const Kit& kit, int channels = PP::kChannels)
{
    for (int ch = 0; ch < channels; ++ch)
    {
        for (const auto& info : syd::paramTable())
            if (info.id != syd::Param::EchoBpm && e.param(ch, info.id) != kit.channels[size_t(ch)][info.id])
                e.setParam(ch, info.id, kit.channels[size_t(ch)][info.id]);
        e.setVelocityCurve(ch, kit.velocityCurve[size_t(ch)]);
    }
    e.setEchoTempo(kit.echoTempo);
}

struct EngineRender
{
    Channels out;
    std::vector<std::vector<int64_t>> starts; // per channel in engineStartsFor: engine frames of voice starts
    std::vector<std::vector<int64_t>> echoStarts;
};

// The engine alone at its own rate, through the same resampler.
EngineRender renderEngine(const Run& run)
{
    syd::Engine engine(false);
    if (PP::kSingle)
        for (int ch = 1; ch < syd::kNumChannels; ++ch)
            engine.setMute(ch, true);
    engine.setHostTempo(run.bpm > 0.0 ? run.bpm : 120.0, run.bpm > 0.0);
    if (run.setupEngine)
        run.setupEngine(engine);

    const int channels = 2 * PP::kOutputBuses;
    syd::Resampler rs;
    rs.setup(run.rate, channels);
    EngineRender r;
    r.out.assign(size_t(channels), std::vector<float>(size_t(run.length)));
    r.starts.resize(syd::kNumChannels);
    r.echoStarts.resize(syd::kNumChannels);
    size_t nextChange = 0, nextHit = 0;
    syd::FrameOutput frame {};
    std::array<float, syd::Resampler::kMaxChannels> v {}, s {};
    auto renderOne = [&]
    {
        const int64_t f = rs.framesPushed();
        while (nextChange < run.changes.size() && rs.frameForHostSample(run.changes[nextChange].pos) <= f)
            run.changes[nextChange++].engine(engine);
        while (nextHit < run.hits.size() && rs.frameForHostSample(run.hits[nextHit].pos) <= f)
        {
            const auto& h = run.hits[nextHit++];
            if (PP::kSingle)
                engine.noteOn(0, h.velocity);
            else
                engine.noteOnNote(h.note, h.velocity, h.midiChannel);
        }
        engine.renderFrame(frame);
        for (const auto& st : engine.voiceStarts())
            (st.echo ? r.echoStarts : r.starts)[size_t(st.ch)].push_back(f);
        constexpr float scale = 1.0f / 2147483648.0f;
        for (int b = 0; b < PP::kOutputBuses; ++b)
        {
            v[size_t(2 * b)] = float(frame[size_t(b)][0]) * scale;
            v[size_t(2 * b + 1)] = float(frame[size_t(b)][1]) * scale;
        }
        rs.push(v.data());
    };
    for (int64_t i = 0; i < run.length; ++i)
    {
        while (rs.framesPushed() < rs.framesNeeded())
            renderOne();
        rs.pull(s.data());
        for (int c = 0; c < channels; ++c)
            r.out[size_t(c)][size_t(i)] = s[size_t(c)];
    }
    return r;
}

struct Diff
{
    int64_t count = 0, first = -1;
    int channel = -1;
    double maxAbs = 0.0, peak = 0.0;
};

Diff compare(const Channels& a, const Channels& b)
{
    Diff d;
    for (size_t c = 0; c < std::min(a.size(), b.size()); ++c)
        for (size_t i = 0; i < a[c].size(); ++i)
        {
            d.peak = std::max(d.peak, double(std::abs(a[c][i])));
            if (a[c][i] != b[c][i])
            {
                if (d.first < 0 || int64_t(i) < d.first)
                {
                    d.first = int64_t(i);
                    d.channel = int(c);
                }
                ++d.count;
                d.maxAbs = std::max(d.maxAbs, double(std::abs(a[c][i] - b[c][i])));
            }
        }
    if (a.size() != b.size())
        d.count = -1;
    return d;
}

juce::String describe(const Diff& d)
{
    if (d.count == 0)
        return "identical (peak " + juce::String(d.peak, 3) + ")";
    return juce::String(d.count) + " samples differ, first at " + juce::String(d.first) + " on output channel "
           + juce::String(d.channel) + ", max difference " + juce::String(d.maxAbs, 9);
}

double rms(const std::vector<float>& x, int64_t from, int64_t to)
{
    double s = 0.0;
    from = std::max<int64_t>(0, from);
    to = std::min<int64_t>(int64_t(x.size()), to);
    for (int64_t i = from; i < to; ++i)
        s += double(x[size_t(i)]) * x[size_t(i)];
    return to > from ? std::sqrt(s / double(to - from)) : 0.0;
}

double peakOf(const std::vector<float>& x, int64_t from = 0, int64_t to = -1)
{
    if (to < 0)
        to = int64_t(x.size());
    double p = 0.0;
    for (int64_t i = std::max<int64_t>(0, from); i < std::min<int64_t>(to, int64_t(x.size())); ++i)
        p = std::max(p, double(std::abs(x[size_t(i)])));
    return p;
}

// Largest sample-to-sample step in [from, to): a click shows as a step far above the signal's own.
double maxStep(const std::vector<float>& x, int64_t from, int64_t to)
{
    double m = 0.0;
    for (int64_t i = std::max<int64_t>(1, from); i < std::min<int64_t>(to, int64_t(x.size())); ++i)
        m = std::max(m, double(std::abs(x[size_t(i)] - x[size_t(i - 1)])));
    return m;
}

const Kit& bankKit(int bank, int index) { return presets::kitBanks()[size_t(bank)].kits[size_t(index)].kit; }

bool finite(const Channels& c)
{
    for (const auto& x : c)
        for (float v : x)
            if (!std::isfinite(v))
                return false;
    return true;
}

void checkRt(const juce::String& what)
{
#if SYD_RT_HOOKS
    const long a = rt::allocs.exchange(0), f = rt::frees.exchange(0), l = rt::locks.exchange(0);
    check(a == 0 && f == 0 && l == 0, what + ": no allocation, free or mutex lock in processBlock (" + juce::String(a) + "/"
                                          + juce::String(f) + "/" + juce::String(l) + ")");
#else
    juce::ignoreUnused(what);
#endif
}

// ---------------------------------------------------------------------------------- the checks

// Hits on every channel (Syd Drums: notes 36..41) at fixed positions, some in the same sample.
std::vector<Hit> standardHits(double rate, double seconds)
{
    std::vector<Hit> hits;
    const int64_t total = int64_t(rate * seconds);
    const int64_t at[] = { 0, 1, 2205, 4410, 9999, 20000, 20000, 20001, 33333, 47999, 50000, 64000 };
    int k = 0;
    for (int64_t step = 0; step < total; step += 70000)
        for (int64_t a : at)
        {
            if (step + a >= total)
                continue;
            hits.push_back({ step + a, 36 + (k % 6), 30 + (k * 37) % 98, 1 });
            ++k;
        }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& x, const Hit& y) { return x.pos < y.pos; });
    return hits;
}

void identityChecks()
{
    std::printf("plugin output against the engine\n");
    const auto& banks = presets::kitBanks();
    // FACTORY kits spread over the bank and TECHNO/ELECTRO kits (several waves, echo, mute groups).
    std::vector<std::pair<int, int>> kits = { { 0, 0 }, { 0, 17 }, { 0, 63 }, { 0, 121 }, { 0, 199 } };
    if (banks.size() > 1)
        for (int i : { 0, 9, int(banks[1].kits.size()) - 1 })
            kits.push_back({ 1, i });
    const std::vector<std::vector<int>> blockSets = { { 32 }, { 1, 37, 480, 4096, 100, 13 }, { 1024 } };
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (size_t k = 0; k < kits.size(); ++k)
        {
            const auto [bank, index] = kits[k];
            const Kit& kit = bankKit(bank, index);
            Run run;
            run.rate = rate;
            run.length = int64_t(rate * 2.0);
            run.hits = standardHits(rate, 2.0);
            run.setupPlugin = [&kit](PP& p) { p.loadKit(kit); };
            run.setupEngine = [&kit](syd::Engine& e) { loadKitIntoEngine(e, kit); };
            const auto ref = renderEngine(run);
            // all block patterns at one kit per rate, one pattern for the others
            const size_t sets = k == 0 ? blockSets.size() : 1;
            for (size_t s = 0; s < sets; ++s)
            {
                run.blocks = blockSets[(s + k) % blockSets.size()];
                const auto d = compare(renderPlugin(run), ref.out);
                check(d.count == 0 && d.peak > 0.0, banks[size_t(bank)].name + " " + juce::String(index + 1) + " \"" + kit.name + "\" at "
                                                        + juce::String(rate, 0) + " Hz, blocks " + juce::String(run.blocks[0])
                                                        + (run.blocks.size() > 1 ? " (mixed)" : "") + ": " + describe(d));
            }
        }
    checkRt("identity renders");
}

// The master effects (decision 23): the plugin's main output equals the engine's, resampled, run
// through syd::MasterFx with the same settings at the same positions; OUT 1..6 never see them.
void masterFxChecks()
{
    std::printf("master effects\n");
    const Kit& kit = bankKit(0, 17);
    struct Step
    {
        int64_t pos;
        syd::MasterFx::Settings s;
    };
    auto toParams = [](PP& p, const syd::MasterFx::Settings& s)
    {
        setParam(p, "master_compressor", juce::roundToInt(s.compressor * 100));
        setParam(p, "master_drive", juce::roundToInt(s.drive * 100));
        setParam(p, "master_crunch", juce::roundToInt(s.crunch * 100));
        setParam(p, "master_transients", juce::roundToInt(s.transients * 100) + 100);
    };
    for (double rate : { 44100.0, 96000.0 })
    {
        const std::vector<Step> steps = { { 0, { 0.4f, 0.3f, 0.5f, 0.6f } },
                                          { int64_t(0.7 * rate), { 0.9f, 0, 0.2f, -0.8f } },
                                          { int64_t(1.3 * rate), {} } }; // off: fades out, then bypassed
        Run run;
        run.rate = rate;
        run.length = int64_t(rate * 2.0);
        run.hits = standardHits(rate, 2.0);
        run.setupPlugin = [&](PP& p)
        {
            p.loadKit(kit);
            toParams(p, steps[0].s);
            if (!PP::kSingle)
                p.setSetup(PP::kOutput, 1, 2); // channel 2 on OUT 2
        };
        run.setupEngine = [&](syd::Engine& e)
        {
            loadKitIntoEngine(e, kit);
            if (!PP::kSingle)
                e.setOutput(1, 2);
        };
        for (size_t i = 1; i < steps.size(); ++i)
            run.changes.push_back({ steps[i].pos, [&, i](PP& p) { toParams(p, steps[i].s); }, [](syd::Engine&) {} });

        auto ref = renderEngine(run).out;
        const auto plain = ref;
        syd::MasterFx fx;
        fx.prepare(rate);
        for (size_t i = 0; i < steps.size(); ++i)
        {
            const int64_t from = steps[i].pos, to = i + 1 < steps.size() ? steps[i + 1].pos : run.length;
            fx.set(steps[i].s);
            fx.process(ref[0].data() + from, ref[1].data() + from, int(to - from));
        }
        for (const auto& blocks : std::vector<std::vector<int>> { { 512 }, { 1, 37, 480, 4096, 100, 13 } })
        {
            run.blocks = blocks;
            const auto out = renderPlugin(run);
            const auto d = compare(out, ref);
            check(d.count == 0, "main output through the master effects at " + juce::String(rate, 0) + " Hz, blocks "
                                    + juce::String(blocks[0]) + (blocks.size() > 1 ? " (mixed)" : "") + ": " + describe(d));
        }
        const int64_t mid = int64_t(0.5 * rate);
        check(rms(ref[0], 0, mid) > 1.2 * rms(plain[0], 0, mid), "the effects change the main output");
        if (!PP::kSingle)
            check(peakOf(ref[4]) > 0.01, "OUT 2 sounds, without the effects (part of the comparison above)");
        const int64_t tail = int64_t(1.4 * rate);
        bool untouched = true;
        for (int64_t i = tail; i < run.length; ++i)
            untouched = untouched && ref[0][size_t(i)] == plain[0][size_t(i)];
        check(untouched, "switched off, the main output is the engine's again, bit for bit");
    }
    checkRt("master effects");
}

// A kit with channel 1 sounding a plain tone (no noise, no click), the rest silent.
Kit toneKit(int wave, int decay = 40)
{
    Kit kit;
    kit.name = "TONE";
    for (int ch = 0; ch < syd::kNumChannels; ++ch)
    {
        auto& c = kit.channels[size_t(ch)];
        c[syd::Param::ToneWave] = wave;
        c[syd::Param::Mix] = 40; // tone only
        c[syd::Param::ToneDecay] = decay;
        c[syd::Param::Level] = ch == 0 ? 50 : 0;
    }
    return kit;
}

void kitLoadChecks()
{
    std::printf("kit loads and preset changes while sounding (deferred wave switch)\n");
    const double rate = 48000.0;
    // waves: A1 Sine (0) to d1 (26), F1 (9) to C1 (35), r1 (6) to A3 (2); hits keep playing after the load
    const std::pair<int, int> pairs[] = { { 0, 26 }, { 9, 35 }, { 6, 2 }, { 26, 0 } };
    for (const auto& [from, to] : pairs)
    {
        static Kit a, b;
        a = toneKit(from, 45);
        b = toneKit(to, 45);
        const int64_t load = int64_t(0.3 * rate) + 7;
        Run run;
        run.rate = rate;
        run.length = int64_t(1.2 * rate);
        run.blocks = { 64, 100, 512 };
        run.hits = { { 0, 36, 120, 1 }, { int64_t(0.7 * rate), 36, 120, 1 } };
        run.setupPlugin = [](PP& p) { p.loadKit(a); };
        run.setupEngine = [](syd::Engine& e) { loadKitIntoEngine(e, a); };
        run.changes.push_back({ load, [](PP& p) { p.loadKit(b); }, [](syd::Engine& e) { changeKitInEngine(e, b); } });
        const auto out = renderPlugin(run);
        const auto ref = renderEngine(run);
        const auto d = compare(out, ref.out);
        const auto& names = syd::host::listNames(int(syd::Param::ToneWave));
        const juce::String what = juce::String(names[size_t(from)]) + " to " + names[size_t(to)];
        check(d.count == 0, what + ": plugin equals the engine through the load: " + describe(d));

        // The load is heard latency samples later. The old tone is faded out over about 27 ms:
        // no step larger than the tone's own, then silence until the next hit.
        PP probe;
        probe.prepareToPlay(rate, 512);
        const int64_t at = load + probe.getLatencySamples();
        const auto& l = out[0];
        const double before = maxStep(l, at - 2400, at);
        const double after = maxStep(l, at, at + 2400);
        const double tail = rms(l, at + int64_t(0.03 * rate), at + int64_t(0.35 * rate));
        const double level = rms(l, at - 4800, at);
        check(after <= before * 1.05 + 1e-6, what + ": no click at the load (largest step " + juce::String(after, 5) + " after, "
                                                 + juce::String(before, 5) + " before)");
        check(level > 1e-3 && tail < level * 1e-3, what + ": the old note is gone 30 ms after the load (rms "
                                                        + juce::String(20.0 * std::log10(tail / level + 1e-12), 1) + " dB)");
        const int64_t hit2 = int64_t(0.7 * rate) + probe.getLatencySamples();
        check(peakOf(l, hit2, hit2 + 4800) > 0.05, what + ": the next hit plays the new wave");
    }

    // A preset change through the browser while all six channels ring, with hits running on.
    {
        static Kit a, b;
        a = bankKit(0, 3);
        b = bankKit(presets::kitBanks().size() > 1 ? 1 : 0, 5);
        Run run;
        run.rate = rate;
        run.length = int64_t(2.0 * rate);
        run.blocks = { 256 };
        for (int i = 0; i < 24; ++i)
            run.hits.push_back({ int64_t(i * 0.08 * rate), 36 + i % 6, 100, 1 });
        run.setupPlugin = [](PP& p) { p.loadKit(a); };
        run.setupEngine = [](syd::Engine& e) { loadKitIntoEngine(e, a); };
        run.changes.push_back({ int64_t(0.9 * rate), [](PP& p) { p.loadKit(b); }, [](syd::Engine& e) { changeKitInEngine(e, b); } });
        run.changes.push_back({ int64_t(1.3 * rate), [](PP& p) { p.loadKit(a); }, [](syd::Engine& e) { changeKitInEngine(e, a); } });
        const auto out = renderPlugin(run);
        const auto d = compare(out, renderEngine(run).out);
        check(d.count == 0, "kit to kit and back while six channels play: plugin equals the engine: " + describe(d));
        check(finite(out) && rms(out[0], int64_t(1.95 * rate), int64_t(2.0 * rate)) < rms(out[0], int64_t(0.5 * rate), int64_t(0.9 * rate)),
              "the sound decays after the last hit (no stuck notes)");
    }
    checkRt("kit loads");
}

void featureChecks()
{
    const double rate = 48000.0;
    const Kit base = bankKit(0, 0);

    // Echo Sync with a host tempo: the repeats land on the grid.
    std::printf("echo sync with a host tempo\n");
    for (double bpm : { 120.0, 128.0 })
        for (int division : { 5, 7 }) // 1/8, 1/16 D
        {
            static Kit kit;
            kit = toneKit(0, 20);
            kit.channels[0][syd::Param::EchoAmount] = 20;
            kit.channels[0][syd::Param::EchoFeedback] = 8;
            Run run;
            run.rate = rate;
            run.bpm = bpm;
            run.length = int64_t(1.5 * rate);
            run.blocks = { 128, 77 };
            const int64_t hitPos = 1234;
            run.hits = { { hitPos, 36, 127, 1 } };
            run.setupPlugin = [division](PP& p)
            {
                p.loadKit(kit);
                setParam(p, "echo_sync", 1);
                setParam(p, "echo_division", division);
            };
            run.setupEngine = [division](syd::Engine& e)
            {
                loadKitIntoEngine(e, kit);
                e.setEchoSync(true);
                e.setEchoDivision(division);
            };
            const auto ref = renderEngine(run);
            const auto d = compare(renderPlugin(run), ref.out);
            const double beats = division == 5 ? 0.5 : 0.375;
            const double period = beats * 60.0 / bpm * syd::kFs; // engine frames
            // The hit starts at the boundary before frame ceil(hitPos * Fs / rate); repeat k is due
            // k periods after that start and begins at the first frame boundary at or after it.
            const double t0 = ref.starts[0].empty() ? -1.0 : double(ref.starts[0][0]);
            const auto& reps = ref.echoStarts[0];
            double worst = t0 < 0.0 ? 99.0 : 0.0;
            for (size_t k = 0; k < reps.size(); ++k)
            {
                const double due = t0 + double(k + 1) * period;
                worst = std::max(worst, std::abs(double(reps[k]) - std::ceil(due)));
            }
            const juce::String what = juce::String(bpm, 0) + " BPM " + (division == 5 ? "1/8" : "1/16 D");
            check(d.count == 0, what + ": plugin equals the engine: " + describe(d));
            check(reps.size() >= 3 && worst == 0.0, what + ": " + juce::String(int(reps.size())) + " repeats, each on the first engine frame at or after its grid time (worst "
                                                        + juce::String(worst, 0) + " frames off)");
        }

    if (!PP::kSingle)
    {
        // Multi-out: a channel on OUT n leaves MAIN; with OUT n disabled it plays on MAIN.
        std::printf("outputs, mute groups, chromatic mode, velocity curves, MIDI channel\n");
        {
            Run run;
            run.rate = rate;
            run.length = int64_t(0.5 * rate);
            run.hits = { { 100, 37, 110, 1 } }; // channel 2
            run.setupPlugin = [&base](PP& p)
            {
                p.loadKit(base);
                p.setSetup(PP::kOutput, 1, 3);
            };
            run.setupEngine = [&base](syd::Engine& e)
            {
                loadKitIntoEngine(e, base);
                e.setOutput(1, 3);
            };
            const auto out = renderPlugin(run);
            const auto d = compare(out, renderEngine(run).out);
            check(d.count == 0, "channel 2 on OUT 3: plugin equals the engine: " + describe(d));
            check(peakOf(out[0]) == 0.0 && peakOf(out[1]) == 0.0 && peakOf(out[6]) > 0.01 && peakOf(out[7]) > 0.01,
                  "channel 2 on OUT 3 leaves MAIN silent and sounds on OUT 3");
            double others = 0.0;
            for (int c = 2; c < 14; ++c)
                if (c != 6 && c != 7)
                    others = std::max(others, peakOf(out[size_t(c)]));
            check(others == 0.0, "the other outputs stay silent");

            // Routing changes while the channel sounds: OUT 3, back to MAIN, OUT 5. Only the
            // outputs a channel plays on are resampled; the rest must still match the engine.
            Run moves = run;
            moves.length = int64_t(1.0 * rate);
            moves.blocks = { 100, 333 };
            moves.hits = { { 100, 37, 110, 1 }, { 30000, 37, 110, 1 } };
            moves.changes = { { 9000, [](PP& p) { p.setSetup(PP::kOutput, 1, 0); }, [](syd::Engine& e) { e.setOutput(1, 0); } },
                              { 20000, [](PP& p) { p.setSetup(PP::kOutput, 1, 5); }, [](syd::Engine& e) { e.setOutput(1, 5); } },
                              { 30001, [](PP& p) { p.setSetup(PP::kOutput, 1, 3); }, [](syd::Engine& e) { e.setOutput(1, 3); } } };
            const auto dm = compare(renderPlugin(moves), renderEngine(moves).out);
            check(dm.count == 0, "channel 2 moved between OUT 3, MAIN and OUT 5 while sounding: plugin equals the engine: " + describe(dm));

            PP proc;
            proc.enableAllBuses();
            auto layout = proc.getBusesLayout();
            layout.outputBuses.getReference(3) = juce::AudioChannelSet::disabled();
            check(proc.setBusesLayout(layout), "OUT 3 can be disabled");
            const auto out2 = renderPlugin(run, &proc);
            check(peakOf(out2[0]) > 0.01, "with OUT 3 disabled channel 2 plays on MAIN");
        }

        // Mute groups: channel 1 and 2 in a group; a hit on 2 chokes 1.
        {
            static Kit kit;
            kit = toneKit(0, 50);
            kit.channels[1] = kit.channels[0];
            for (bool group : { false, true })
            {
                kit.channels[0][syd::Param::MuteGroup] = group ? 1 : 0;
                kit.channels[1][syd::Param::MuteGroup] = group ? 1 : 0;
                Run run;
                run.rate = rate;
                run.length = int64_t(0.8 * rate);
                run.hits = { { 0, 36, 120, 1 }, { int64_t(0.3 * rate), 37, 120, 1 } };
                run.setupPlugin = [](PP& p)
                {
                    p.loadKit(kit);
                    p.setSetup(PP::kOutput, 0, 1);
                    p.setSetup(PP::kOutput, 1, 2);
                };
                run.setupEngine = [](syd::Engine& e)
                {
                    loadKitIntoEngine(e, kit);
                    e.setOutput(0, 1);
                    e.setOutput(1, 2);
                };
                const auto out = renderPlugin(run);
                const auto d = compare(out, renderEngine(run).out);
                const int64_t lat = int64_t(run.rate) / 1000; // after the choke's release
                const double before = rms(out[2], int64_t(0.25 * rate), int64_t(0.3 * rate));
                const double after = rms(out[2], int64_t(0.3 * rate) + 60 * lat, int64_t(0.3 * rate) + 120 * lat);
                if (group)
                    check(d.count == 0 && after < before * 0.01,
                          "mute group: a hit on channel 2 chokes channel 1 (" + juce::String(20.0 * std::log10(after / before + 1e-12), 1) + " dB); " + describe(d));
                else
                    check(d.count == 0 && after > before * 0.3, "without the group channel 1 rings on; " + describe(d));
            }
        }

        // Chromatic mode: channel 1 on MIDI channel 3, the note sets the pitch.
        {
            Run run;
            run.rate = rate;
            run.length = int64_t(1.0 * rate);
            run.hits = { { 0, 60, 100, 3 }, { 12000, 72, 100, 3 }, { 24000, 48, 100, 3 }, { 36000, 36, 100, 1 } };
            run.setupPlugin = [&base](PP& p)
            {
                p.loadKit(base);
                p.setSetup(PP::kChromatic, 0, 1);
                p.setSetup(PP::kChromaticChannel, 0, 3);
            };
            run.setupEngine = [&base](syd::Engine& e)
            {
                loadKitIntoEngine(e, base);
                e.setChromatic(0, true);
                e.setChromaticChannel(0, 3);
            };
            PP proc;
            proc.enableAllBuses();
            const auto out = renderPlugin(run, &proc);
            const auto d = compare(out, renderEngine(run).out);
            check(d.count == 0, "chromatic mode: plugin equals the engine: " + describe(d));
            // A chromatic channel leaves the note map (voice.md 2.1), so note 36 on MIDI channel 1
            // does not reach it; the engine does the same.
            check(proc.hitCount(0) == 3, "chromatic channel 1 plays the three notes on MIDI channel 3 and ignores note 36 on channel 1 ("
                                             + juce::String(proc.hitCount(0)) + " hits)");
            // the same hit an octave apart differs
            const int lat = proc.getLatencySamples();
            const auto seg = [&](int64_t at) { return std::vector<float>(out[0].begin() + at + lat, out[0].begin() + at + lat + 2000); };
            check(seg(0) != seg(12000), "note 72 sounds different from note 60");
        }

        // Velocity curves: every curve against the engine; LOG and OFFSET change the level of a soft hit.
        {
            double linPeak = 0.0;
            for (int curve = 0; curve < 6; ++curve)
            {
                Run run;
                run.rate = rate;
                run.length = int64_t(0.4 * rate);
                run.hits = { { 0, 36, 40, 1 } };
                run.setupPlugin = [&base, curve](PP& p)
                {
                    p.loadKit(base);
                    p.setSetup(PP::kVelocityCurve, 0, curve);
                };
                run.setupEngine = [&base, curve](syd::Engine& e)
                {
                    loadKitIntoEngine(e, base);
                    e.setVelocityCurve(0, curve);
                };
                const auto out = renderPlugin(run);
                const auto d = compare(out, renderEngine(run).out);
                const double pk = peakOf(out[0]);
                if (curve == 0)
                    linPeak = pk;
                check(d.count == 0 && (curve == 0 || std::abs(pk - linPeak) > 1e-4),
                      "velocity curve " + juce::String(curve) + ": plugin equals the engine, velocity 40 peaks at " + juce::String(pk, 4));
            }
        }

        // MIDI channel filter.
        {
            Run run;
            run.rate = rate;
            run.length = int64_t(0.3 * rate);
            run.hits = { { 0, 36, 100, 1 }, { 100, 37, 100, 10 }, { 200, 38, 100, 16 }, { 300, 39, 100, 10 } };
            run.setupPlugin = [&base](PP& p)
            {
                p.loadKit(base);
                p.setMidiChannel(10);
            };
            run.setupEngine = [&base](syd::Engine& e)
            {
                loadKitIntoEngine(e, base);
                e.setMidiChannel(10);
            };
            PP proc;
            proc.enableAllBuses();
            const auto out = renderPlugin(run, &proc);
            const auto d = compare(out, renderEngine(run).out);
            check(d.count == 0 && proc.hitCount(0) == 0 && proc.hitCount(1) == 1 && proc.hitCount(2) == 0 && proc.hitCount(3) == 1,
                  "MIDI channel 10: only notes on channel 10 play; plugin equals the engine: " + describe(d));
        }

        // MIDI learn: the next note sets channel 4's note.
        {
            PP proc;
            proc.prepareToPlay(rate, 256);
            proc.armLearn(3);
            juce::AudioBuffer<float> buffer(proc.getTotalNumOutputChannels(), 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(5, 70, juce::uint8(90)), 10);
            {
                rt::Scope s;
                proc.processBlock(buffer, midi);
            }
            check(proc.setup(PP::kMidiNote, 3) == 70 && proc.learnChannel() < 0 && proc.hitCount(3) == 1,
                  "MIDI learn takes note 70 for channel 4 and plays it");
        }
    }
    else
    {
        // Syd Drums Single: any note on any MIDI channel plays the channel.
        std::printf("Syd Drums Single\n");
        Run run;
        run.rate = rate;
        run.length = int64_t(1.0 * rate);
        run.hits = { { 0, 0, 100, 1 }, { 5000, 36, 64, 7 }, { 10000, 60, 127, 16 }, { 15000, 127, 20, 3 }, { 20000, 41, 90, 10 } };
        run.setupPlugin = [&base](PP& p) { p.loadKit(base); };
        run.setupEngine = [&base](syd::Engine& e) { loadKitIntoEngine(e, base, 1); };
        PP proc;
        proc.enableAllBuses();
        const auto out = renderPlugin(run, &proc);
        const auto d = compare(out, renderEngine(run).out);
        check(proc.hitCount(0) == 5, "notes 0, 36, 60, 127 and 41 on MIDI channels 1, 7, 16, 3 and 10 all play (" + juce::String(proc.hitCount(0)) + " hits)");
        check(d.count == 0, "plugin equals the engine: " + describe(d));

        // With Chromatic on, every note still plays (whatever its MIDI channel) and sets the pitch.
        Run chr = run;
        chr.setupPlugin = [&base](PP& p)
        {
            p.loadKit(base);
            p.setSetup(PP::kChromatic, 0, 1);
            p.setSetup(PP::kChromaticChannel, 0, 7);
        };
        PP proc2;
        proc2.enableAllBuses();
        const auto outChr = renderPlugin(chr, &proc2);
        const int lat = proc2.getLatencySamples();
        const auto seg = [&](const Channels& c, int64_t at) { return std::vector<float>(c[0].begin() + at + lat, c[0].begin() + at + lat + 2000); };
        check(proc2.hitCount(0) == 5 && seg(outChr, 15000) != seg(out, 15000) && seg(outChr, 0) != seg(outChr, 10000),
              "with Chromatic on every note still plays and the note sets the pitch (" + juce::String(proc2.hitCount(0)) + " hits)");
    }
    checkRt("feature renders");
}

// ------------------------------------------------------------------------------------ state

void stateChecks()
{
    std::printf("state, USER bank and presets\n");
    juce::Random rng(7);
    PP a;
    for (auto* param : a.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param))
        {
            const int steps = juce::jmax(2, ranged->getNumSteps());
            ranged->setValueNotifyingHost(float(rng.nextInt(steps)) / float(steps - 1));
        }
    for (int ch = 0; ch < PP::kChannels; ++ch)
    {
        a.setSetup(PP::kMidiNote, ch, 20 + rng.nextInt(100));
        a.setSetup(PP::kVelocityCurve, ch, rng.nextInt(6));
        a.setSetup(PP::kChromatic, ch, rng.nextInt(2));
        a.setSetup(PP::kChromaticChannel, ch, 1 + rng.nextInt(16));
        a.setSetup(PP::kOutput, ch, rng.nextInt(7));
    }
    a.setMidiChannel(PP::kSingle ? 0 : 5);
    a.setPresetRef({ 0, 42 });
    juce::MemoryBlock state;
    a.getStateInformation(state);

    PP b;
    b.setStateInformation(state.getData(), int(state.getSize()));
    bool same = true;
    for (int i = 0; i < a.getParameters().size(); ++i)
        same = same && a.getParameters()[i]->getValue() == b.getParameters()[i]->getValue();
    for (int f = 0; f < PP::kNumSetupFields; ++f)
        for (int ch = 0; ch < PP::kChannels; ++ch)
            if (!(PP::kSingle && f == PP::kOutput)) // Syd Drums Single has no output selector
                same = same && a.setup(PP::SetupField(f), ch) == b.setup(PP::SetupField(f), ch);
    same = same && a.midiChannel() == b.midiChannel() && b.presetRef().bank == 0 && b.presetRef().index == 42;
    check(same, "every host parameter, the MIDI setup, outputs and the preset reference survive a save and restore");

    // the restored instance sounds the same
    {
        Run run;
        run.rate = 48000.0;
        run.length = 48000;
        for (int i = 0; i < 12; ++i)
            run.hits.push_back({ int64_t(i * 3000), 36 + i % 6, 100, 1 });
        // play every channel whatever its note: chromatic channels and learned notes aside
        auto out1 = renderPlugin(run, &a, false);
        auto out2 = renderPlugin(run, &b, false);
        check(compare(out1, out2).count == 0, "the restored instance renders the same audio");
    }

    // the other plugin's state is refused and leaves this one alone
    {
        juce::ValueTree other(PP::kSingle ? "SydDrums" : "SydDrumsSingle");
        other.setProperty("kitName", "OTHER", nullptr);
        juce::MemoryBlock foreign;
        if (auto xml = other.createXml())
            juce::AudioProcessor::copyXmlToBinary(*xml, foreign);
        b.setStateInformation(foreign.getData(), int(foreign.getSize()));
        b.setStateInformation("garbage", 7);
        juce::MemoryBlock again;
        b.getStateInformation(again);
        check(again == state, "a state from the other plugin, or garbage, is ignored");
    }

#if !SYD_SINGLE
    // USER bank: store, read back in another instance, clear.
    {
        const auto file = UserBank::file();
        const bool private_ = file.getFullPathName().contains("syd-plugin-check-");
        check(private_, "the USER bank is in the test folder: " + file.getFullPathName());
        if (private_) // never write to the real USER bank
        {
        Kit kit = bankKit(0, 10);
        kit.name = "my kit 1";
        a.userBank.store(7, kit);
        UserBank other;
        Kit back = other.kit(7);
        check(back.name == "MY KIT 1" && (back.name = kit.name, back == kit) && file.existsAsFile(),
              "a kit stored in USER slot 8 reads back in another instance (name cleaned to MY KIT 1)");
        check(other.firstInit() == 0 && !other.isInit(7), "the other slots stay INIT");
        other.clear(7);
        a.userBank.reload();
        check(a.userBank.isInit(7), "clearing the slot reaches the other instance after a reload");
        }
    }
#endif

    // Every built-in kit loads through the browser path and plays finite audio; for Syd Drums
    // every kit also renders equal to the engine.
    {
        int kits = 0, bad = 0, differ = 0;
        PP proc;
        proc.enableAllBuses();
        proc.prepareToPlay(48000.0, 512);
        for (size_t bk = 0; bk < presets::kitBanks().size(); ++bk)
            for (size_t i = 0; i < presets::kitBanks()[bk].kits.size(); ++i)
            {
                const Kit& kit = presets::kitBanks()[bk].kits[i].kit;
                proc.undoable([&] { proc.loadKit(kit); });
                proc.setPresetRef({ int(bk), int(i) });
                Run run;
                run.rate = 48000.0;
                run.length = 24000;
                run.blocks = { 512 };
                for (int c = 0; c < 6; ++c)
                    run.hits.push_back({ int64_t(c * 1000), 36 + c, 110, 1 });
                run.setupPlugin = [&kit](PP& p) { p.loadKit(kit); };
                run.setupEngine = [&kit](syd::Engine& e) { loadKitIntoEngine(e, kit); };
                const auto out = renderPlugin(run);
                ++kits;
                if (!finite(out))
                    ++bad;
                if (compare(out, renderEngine(run).out).count != 0)
                    ++differ;
            }
        check(kits > 200 && bad == 0, juce::String(kits) + " built-in kits load and play finite audio");
        check(differ == 0, "every built-in kit renders equal to the engine (" + juce::String(differ) + " differ)");
        check(proc.canUndo(), "kit loads are undo steps");
    }
    checkRt("preset renders");
}

// Many notes in one host sample: the queue and the engine's note list must not allocate.
void burstCheck()
{
    std::printf("note bursts\n");
    PP proc;
    proc.enableAllBuses();
    proc.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buffer(proc.getTotalNumOutputChannels(), 512);
    juce::MidiBuffer midi;
    midi.ensureSize(16 * 4096);
    for (int i = 0; i < 2000; ++i)
        midi.addEvent(juce::MidiMessage::noteOn(1, 36 + i % 6, juce::uint8(1 + i % 127)), 5);
    for (int k = 0; k < 4; ++k)
    {
        rt::Scope s;
        proc.processBlock(buffer, midi);
        midi.clear();
    }
    checkRt("2000 note-ons in one sample");
}

// The preset browser's preview: an engine of its own, mixed into the main output. It must not
// touch the kit, the parameters, the undo history, the hit lights or the meters, must not
// allocate or lock in processBlock, must end by itself and on stopPreview, and must leave the
// output exactly as it was once it has ended.
void previewChecks()
{
    std::printf("preview\n");
    constexpr double rate = 48000.0;
    constexpr int block = 512;
    const Kit kit = presets::kitBanks().empty() ? Kit {} : bankKit(0, 0);
    auto make = [&](PP& p)
    {
        p.enableAllBuses();
        p.loadKit(kit);
        p.prepareToPlay(rate, block);
    };
    // n samples (rounded up to whole blocks) of the main output's left channel; note > 0: a
    // note at the first sample
    std::map<PP*, int64_t> played;
    auto play = [&](PP& p, int64_t n, int note = 0)
    {
        std::vector<float> out;
        juce::AudioBuffer<float> buffer(p.getTotalNumOutputChannels(), block);
        juce::MidiBuffer midi;
        midi.ensureSize(256);
        for (int64_t pos = 0; pos < n; pos += block)
        {
            midi.clear();
            if (pos == 0 && note > 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, note, juce::uint8(100)), 0);
            {
                rt::Scope scope;
                p.processBlock(buffer, midi);
            }
            out.insert(out.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + block);
            played[&p] += block;
        }
        return out;
    };
    const auto& sounds = presets::sounds();
    check(sounds.size() > 1000, juce::String(int(sounds.size())) + " sounds in the sound library");
    if (sounds.empty())
        return;
    const auto& sound = sounds.front();

    PP proc;
    make(proc);
    play(proc, block);
    const auto before = proc.snapshot();
    const auto kitBefore = proc.currentKit();
    proc.takeMainPeak();
    proc.takeChannelPeak(0);
    const uint32_t hits = proc.hitCount(0);

    proc.previewSound(sound.params, sound.velocityCurve);
    const auto heard = play(proc, int64_t(0.5 * rate));
    check(proc.previewPlaying() && peakOf(heard) > 0.01, "a sound preview plays (peak " + juce::String(peakOf(heard), 3) + ")");
    check(proc.snapshot() == before && proc.currentKit() == kitBefore && !proc.canUndo(),
          "the preview leaves the kit, the parameters, the names and the undo history alone");
    check(proc.hitCount(0) == hits && proc.takeMainPeak() == 0.0f && proc.takeChannelPeak(0) == 0.0f,
          "the preview leaves the hit lights and the meters alone");
    const auto rest = play(proc, int64_t(4.0 * rate));
    const auto tailFrom = int64_t(3.5 * rate);
    check(!proc.previewPlaying() && peakOf(rest, tailFrom, int64_t(rest.size())) == 0.0, "the preview ends by itself, to exact silence");
    checkRt("sound preview");

    if (!PP::kSingle)
    {
        proc.previewKit(bankKit(0, 1));
        const auto k = play(proc, int64_t(1.2 * rate));
        int sounding = 0;
        for (int c = 0; c < 6; ++c)
        {
            const auto at = int64_t(c * 0.18 * rate);
            sounding += peakOf(k, at, at + int64_t(0.1 * rate)) > 0.001 ? 1 : 0;
        }
        check(sounding >= 5, "a kit preview plays the channels one after another (" + juce::String(sounding) + " of 6 windows sound)");
        check(proc.snapshot() == before && proc.currentKit() == kitBefore, "a kit preview leaves the kit alone");
    }
    else
        proc.previewSound(sounds[1].params, sounds[1].velocityCurve);

    // stopPreview: a fade of about 7 ms, then nothing
    {
        if (PP::kSingle)
            play(proc, int64_t(0.2 * rate));
        const auto playing = play(proc, block * 4);
        proc.stopPreview();
        const auto after = play(proc, int64_t(0.3 * rate));
        const double during = maxStep(playing, 0, int64_t(playing.size()));
        check(peakOf(after, int64_t(0.05 * rate), int64_t(after.size())) == 0.0 && !proc.previewPlaying(),
              "stopPreview fades out: silent 50 ms later");
        check(maxStep(after, 0, int64_t(0.05 * rate)) <= during * 1.5 + 1e-4, "no click at the stop (largest step "
              + juce::String(maxStep(after, 0, int64_t(0.05 * rate)), 4) + ", " + juce::String(during, 4) + " while playing)");
    }
    // many previews in a row, faster than they fade: each new one replaces the last
    for (int i = 0; i < 40; ++i)
    {
        const auto& s = sounds[size_t(i * 37) % sounds.size()];
        proc.previewSound(s.params, s.velocityCurve);
        play(proc, block);
        proc.collectPreviews();
    }
    play(proc, int64_t(12.0 * rate));
    check(!proc.previewPlaying(), "40 previews in quick succession end");
    checkRt("preview changes and stops");

    // once a preview has ended, the plugin renders exactly as one that never had a preview
    {
        PP fresh;
        make(fresh);
        play(fresh, block);
        play(fresh, played[&proc] - played[&fresh]);
        const auto a = play(proc, int64_t(1.0 * rate), 36);
        const auto b = play(fresh, int64_t(1.0 * rate), 36);
        check(a == b && peakOf(a) > 0.01, "after the previews the output equals a plugin that never previewed");
    }
    proc.collectPreviews();
}

// -------------------------------------------------------------------------------------- CPU

double threadSeconds() { return tools::threadCpuSeconds(); }

// Six channels on one wave, long decays, hit densely (each channel every 60 ms, staggered).
Kit heavyKit(int wave)
{
    Kit kit;
    kit.name = "HEAVY";
    for (int ch = 0; ch < syd::kNumChannels; ++ch)
    {
        auto& c = kit.channels[size_t(ch)];
        c[syd::Param::ToneWave] = wave;
        c[syd::Param::ToneDecay] = 50;
        c[syd::Param::ToneSpectra] = 50 + 8 * ch;
        c[syd::Param::ToneTimbre] = 30;
        c[syd::Param::Mix] = 25;
        c[syd::Param::NoiseDecay] = 40;
        c[syd::Param::NoiseFilterType] = 1; // LP24, the two-section filter
        c[syd::Param::DistAmount] = 20;
        c[syd::Param::ClickLevel] = 25;
        c[syd::Param::Level] = 40;
        c[syd::Param::TonePitch] = 60 + 20 * ch;
    }
    return kit;
}

double measurePlugin(const Kit& kit, double rate, int block, double seconds)
{
    PP proc;
    proc.enableAllBuses();
    proc.loadKit(kit);
    proc.prepareToPlay(rate, block);
    juce::AudioBuffer<float> buffer(proc.getTotalNumOutputChannels(), block);
    juce::MidiBuffer midi;
    midi.ensureSize(1024);
    const int64_t total = int64_t(rate * seconds);
    const int64_t every = int64_t(0.06 * rate) / 6;
    int64_t nextHit = 0;
    int k = 0;
    double cpu = 0.0;
    for (int64_t pos = 0; pos < total; pos += block)
    {
        midi.clear();
        while (nextHit < pos + block)
        {
            midi.addEvent(juce::MidiMessage::noteOn(1, PP::kSingle ? 36 : 36 + k % 6, juce::uint8(90 + (k * 7) % 37)), int(nextHit - pos));
            ++k;
            nextHit += every;
        }
        const double t0 = threadSeconds();
        proc.processBlock(buffer, midi);
        cpu += threadSeconds() - t0;
    }
    return 100.0 * cpu / (double(total) / rate);
}

int cpuReport()
{
    std::printf("%s processBlock cost, %% of one core (six channels, dense hits)\n", JucePlugin_Name);
    // Engine cost per wave, six channels, to find the heaviest models.
    const auto& names = syd::host::listNames(int(syd::Param::ToneWave));
    std::vector<std::pair<double, int>> perWave;
    for (int w = 0; w < 40; ++w)
    {
        const Kit kit = heavyKit(w);
        syd::Engine e(false);
        loadKitIntoEngine(e, kit, syd::kNumChannels);
        syd::FrameOutput out {};
        const int frames = int(syd::kFs * 4.0);
        const int every = int(0.06 * syd::kFs) / 6;
        const double t0 = threadSeconds();
        for (int f = 0; f < frames; ++f)
        {
            if (f % every == 0)
                e.noteOn((f / every) % 6, 90 + (f / every * 7) % 37);
            e.renderFrame(out);
        }
        perWave.push_back({ 100.0 * (threadSeconds() - t0) / 4.0, w });
    }
    std::sort(perWave.rbegin(), perWave.rend());
    std::printf("  engine alone at 38,086 Hz (six channels on one wave):\n");
    for (const auto& [pct, w] : perWave)
        std::printf("    %-20s %6.2f %%\n", names[size_t(w)].c_str(), pct);

    std::vector<int> waves;
    for (int i = 0; i < 3; ++i)
        waves.push_back(perWave[size_t(i)].second);
    for (int w : { 9, 1, 26 }) // F1, A2, d1 always in the list
        if (std::find(waves.begin(), waves.end(), w) == waves.end())
            waves.push_back(w);
    std::printf("  plugin processBlock:\n  %-20s %7s", "wave", "rate");
    const int blocks[] = { 32, 64, 128, 256, 512, 1024 };
    for (int b : blocks)
        std::printf(" %7d", b);
    std::printf("\n");
    for (int w : waves)
        for (double rate : { 48000.0, 96000.0 })
        {
            std::printf("  %-20s %7.0f", names[size_t(w)].c_str(), rate);
            for (int b : blocks)
                std::printf(" %6.2f%%", measurePlugin(heavyKit(w), rate, b, 6.0));
            std::printf("\n");
        }
    // A mixed heavy kit: one of each heavy family per channel.
    {
        Kit kit = heavyKit(perWave[0].second);
        const int mix[] = { perWave[0].second, 9, 1, 26, 35, 6 };
        for (int ch = 0; ch < 6; ++ch)
            kit.channels[size_t(ch)][syd::Param::ToneWave] = mix[ch];
        for (double rate : { 48000.0, 96000.0 })
        {
            std::printf("  %-20s %7.0f", "mixed heavy kit", rate);
            for (int b : blocks)
                std::printf(" %6.2f%%", measurePlugin(kit, rate, b, 6.0));
            std::printf("\n");
        }
    }
    // Idle: no hits, nothing sounding.
    {
        PP proc;
        proc.enableAllBuses();
        proc.prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> buffer(proc.getTotalNumOutputChannels(), 256);
        juce::MidiBuffer midi;
        double cpu = 0.0;
        for (int i = 0; i < 1875; ++i)
        {
            const double t0 = threadSeconds();
            proc.processBlock(buffer, midi);
            cpu += threadSeconds() - t0;
        }
        std::printf("  idle (nothing sounding) at 48 kHz, block 256: %.2f %%\n", 100.0 * cpu / 10.0);
    }
    return 0;
}

// ---------------------------------------------------------------------------------- editor CPU

int uiCpuReport(int onlyPage, bool withAudio)
{
#if JUCE_MODAL_LOOPS_PERMITTED
    std::printf("%s editor cost with meters and hit lights running\n", JucePlugin_Name);
    PP proc;
    proc.enableAllBuses();
    proc.loadKit(heavyKit(26));
    proc.prepareToPlay(48000.0, 256);

    // The audio thread: processBlock in real time with hits on every channel.
    std::atomic<bool> stop { false };
    std::atomic<double> audioCpu { 0.0 };
    std::thread audio([&]
    {
        juce::AudioBuffer<float> buffer(proc.getTotalNumOutputChannels(), 256);
        juce::MidiBuffer midi;
        midi.ensureSize(256);
        int k = 0;
        double cpu = 0.0;
        auto next = std::chrono::steady_clock::now();
        while (!stop.load())
        {
            midi.clear();
            if (withAudio && k % 10 == 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, 36 + (k / 10) % 6, juce::uint8(110)), 0);
            ++k;
            const double t0 = threadSeconds();
            {
                rt::Scope s;
                proc.processBlock(buffer, midi);
            }
            cpu += threadSeconds() - t0;
            next += std::chrono::microseconds(5333);
            std::this_thread::sleep_until(next);
        }
        audioCpu = cpu;
    });

    struct Window final : juce::DocumentWindow
    {
        Window() : DocumentWindow("syd-plugin-check", juce::Colours::black, 0) {}
    };
    double processStart = 0.0;
    auto processSeconds = [] { return tools::processCpuSeconds(); };
    const int pages[] = { 0, 1 };
    for (int page : pages)
    {
        if ((PP::kSingle && page == 0) || (onlyPage >= 0 && page != onlyPage))
            continue;
        Window window;
        auto* editor = dynamic_cast<PluginEditor*>(proc.createEditor());
        editor->showPage(page);
        window.setContentOwned(editor, true);
        window.setUsingNativeTitleBar(false);
        window.setVisible(true);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(1500); // settle
        const double main0 = threadSeconds();
        processStart = processSeconds();
        const double audio0 = audioCpu.load();
        juce::ignoreUnused(audio0);
        const double seconds = 8.0;
        juce::MessageManager::getInstance()->runDispatchLoopUntil(int(seconds * 1000));
        const double mainCpu = threadSeconds() - main0;
        const double allCpu = processSeconds() - processStart;
        std::printf("  %s page, %s, %d x %d: message thread %.2f %% of one core (30 Hz timer: %.2f ms a frame); whole process %.2f %%\n",
                    page == 0 ? "KIT" : "channel", withAudio ? "hits every 53 ms" : "no hits", editor->getWidth(), editor->getHeight(), 100.0 * mainCpu / seconds,
                    1000.0 * mainCpu / (seconds * 30.0), 100.0 * allCpu / seconds);
        window.clearContentComponent();
    }
    stop = true;
    audio.join();
    checkRt("processBlock while the editor runs");

    // Full repaint of the editor (an upper bound per frame).
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(proc.createEditor());
        for (float scale : { 1.0f, 2.0f })
        {
            const int n = 20;
            const double t0 = threadSeconds();
            for (int i = 0; i < n; ++i)
                editor->createComponentSnapshot(editor->getLocalBounds(), true, scale);
            const double ms = 1000.0 * (threadSeconds() - t0) / n;
            std::printf("  full repaint at %d x %d, scale %.0f: %.2f ms (at 30 Hz %.1f %%, at 60 Hz %.1f %% of one core)\n",
                        editor->getWidth(), editor->getHeight(), scale, ms, ms * 3.0, ms * 6.0);
        }
    }
    return failures == 0 ? 0 : 1;
#else
    std::printf("built without JUCE_MODAL_LOOPS_PERMITTED\n");
    return 1;
#endif
}
} // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0); // every line reaches the log, even before a crash

    // A private USER bank and settings folder, so the test never touches the real ones
    // (UserBank::kTestDataDirVariable; HOME doesn't move the data folder on macOS or Windows).
    const auto home = juce::File::getSpecialLocation(juce::File::tempDirectory)
                          .getChildFile("syd-plugin-check-" + juce::String(juce::Time::currentTimeMillis()));
    home.createDirectory();
    tools::setEnv(UserBank::kTestDataDirVariable, home.getFullPathName().toRawUTF8());
    tools::setEnv("LLOYDSTELLAR_NO_UPDATE_CHECK", "1");

    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String arg = argc > 1 ? argv[1] : "";
    int result = 0;
    if (arg == "--cpu")
        result = cpuReport();
    else if (arg == "--ui-cpu")
        result = uiCpuReport(argc > 2 ? juce::String(argv[2]).getIntValue() : -1, !(argc > 3 && juce::String(argv[3]) == "idle"));
    else
    {
        std::printf("%s %s plugin check\n", JucePlugin_Name, JucePlugin_VersionString);
        rt::allocs = rt::frees = rt::locks = 0;
        if (!PP::kSingle)
            identityChecks();
        kitLoadChecks();
        featureChecks();
        masterFxChecks();
        stateChecks();
        burstCheck();
        previewChecks();
        std::printf(failures == 0 ? "plugin check passed\n" : "%d plugin checks failed\n", failures);
        result = failures == 0 ? 0 : 1;
    }
    home.deleteRecursively();
    return result;
}
