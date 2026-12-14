// syd-render: renders a kit to a WAV file at the engine rate (38,085.9375 Hz), for tests and for
// the comparison with the reference (which lives outside this repository).
//
//   syd-render [--program FILE.nd2p | --bank FILE.nd2_bank --slot N] [--set KEY=VALUE ...]
//              [--hits "t:ch:vel,..."] [--seconds S | --frames N] [--reference] --out out.wav
//
// Module tests can feed the channel tails directly and tap intermediate signals:
//
//   --inject FILE      per-frame tail inputs (format below) instead of the sound generators
//   --tap NAME=FILE    write an intermediate signal: sum, dist, tail or eq (format below)
//   --at F:KEY=VALUE   change a parameter before frame F (repeatable)
//   --bus-out PREFIX   also write PREFIX1.wav .. PREFIX6.wav for OUT 1..OUT 6
//   --no-serialise     reference mode: note events go to the start slot at once, without the
//                      1/1250 s event clock (as the comparison harness writes them)
//   --noise-state N    start state of the shared noise generator (default 0)
//   --tone-random FILE per-hit random values of the tone models, little-endian int16 in draw
//                      order, instead of the engine's own generator (tone-common.md 11)
//   --dump-state       print the derived control words of every channel after loading
//   --dump-tables      print the generated lookup tables and exit
//   --rate HZ          resample the main output to HZ (as the plugin does, latency included) and
//                      write it as 32-bit float; only then do the master effect keys apply
//
// Keys for --set and --at: the globals master_level, noise_independent, echo_sync, echo_tempo,
// echo_division, host_bpm (0 = no host tempo) and midi_channel, and per channel c<1..6>_<key> with
// the keys of docs/spec/parameters.md 5.2 (c1_eq_gain, c3_dist_amount, ...), plus c<n>_mute,
// c<n>_solo, c<n>_output (0 = MAIN, 1..6), c<n>_velocity_curve, c<n>_midi_note and
// bus<1..6>_enabled. tone_wave takes the host list index. Hits use MIDI velocity 1..127.
// With --rate also master_compressor, master_drive and master_crunch (0..100) and
// master_transients (0..200, 100 = off), the master effects (docs/spec/master-fx.md).
//
// --inject format: little-endian, per frame six records (channels 1..6) of 16 bytes:
//   int64 tone accumulator, int16 noise tap word, int16 noise shift (0..16), int16 click word,
//   int16 reserved.
// --tap format: little-endian int64, per frame six values (channels 1..6). sum and dist are
// 40-bit accumulator values, tail and eq are the 32-bit words X_c and Y_c, sign-extended.
// The output WAV is stereo signed 32-bit; its header says 38086 Hz.

#include "Engine.h"
#include "MasterFx.h"
#include "Program.h"
#include "Resampler.h"
#include "Tables.h"
#include "WavWriter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace
{
using namespace syd;

void usage()
{
    std::fprintf(stderr,
                 "usage: syd-render [--program FILE.nd2p | --bank FILE.nd2_bank --slot N] [--set KEY=VALUE ...]\n"
                 "                  [--at FRAME:KEY=VALUE ...] [--hits \"t:ch:vel,...\"] [--seconds S | --frames N]\n"
                 "                  [--reference] [--no-serialise] [--noise-state N] [--tone-random FILE]\n"
                 "                  [--inject FILE] [--tap sum|dist|tail|eq=FILE ...]\n"
                 "                  [--bus-out PREFIX] [--dump-state] [--dump-tables] [--rate HZ] [--out out.wav]\n"
                 "See the comment at the top of src/tools/syd-render/main.cpp for the formats.\n");
}

struct Hit
{
    double t;
    int ch, vel;
};

struct Change
{
    long frame;
    std::string key;
    int value;
};

bool parseHits(const std::string& s, std::vector<Hit>& out)
{
    size_t i = 0;
    while (i < s.size())
    {
        const size_t j = s.find(',', i);
        const std::string tok = s.substr(i, j == std::string::npos ? std::string::npos : j - i);
        Hit h {};
        if (std::sscanf(tok.c_str(), "%lf:%d:%d", &h.t, &h.ch, &h.vel) != 3 || h.ch < 1 || h.ch > 6 || h.vel < 0
            || h.vel > 127 || h.t < 0)
            return false;
        out.push_back(h);
        if (j == std::string::npos)
            break;
        i = j + 1;
    }
    return true;
}

bool splitKeyValue(const std::string& s, std::string& key, int& value)
{
    const size_t eq = s.find('=');
    if (eq == std::string::npos)
        return false;
    key = s.substr(0, eq);
    char* end = nullptr;
    value = int(std::strtol(s.c_str() + eq + 1, &end, 10));
    return end && *end == 0 && eq + 1 < s.size();
}

bool applyChannelSetting(Engine& e, const std::string& key, int value);

// Applies one KEY=VALUE setting; returns false for an unknown key.
bool applySetting(Engine& e, const std::string& key, int value)
{
    if (key == "master_level")
        e.setMasterLevel(value);
    else if (key == "noise_independent")
        e.setIndependentNoise(value != 0);
    else if (key == "echo_sync")
        e.setEchoSync(value != 0);
    else if (key == "echo_tempo")
        e.setEchoTempo(value);
    else if (key == "echo_division")
        e.setEchoDivision(value);
    else if (key == "host_bpm")
        e.setHostTempo(value, value > 0);
    else if (key == "midi_channel")
        e.setMidiChannel(value);
    else
        return applyChannelSetting(e, key, value);
    return true;
}

bool applyChannelSetting(Engine& e, const std::string& key, int value)
{
    int n = 0;
    if (std::sscanf(key.c_str(), "bus%d_enabled", &n) == 1 && n >= 1 && n <= 6)
    {
        e.setBusEnabled(n, value != 0);
        return true;
    }
    if (key.size() > 3 && key[0] == 'c' && key[1] >= '1' && key[1] <= '6' && key[2] == '_')
    {
        const int ch = key[1] - '1';
        const std::string k = key.substr(3);
        if (k == "mute")
            e.setMute(ch, value != 0);
        else if (k == "solo")
            e.setSolo(ch, value != 0);
        else if (k == "output")
            e.setOutput(ch, value);
        else if (k == "velocity_curve")
            e.setVelocityCurve(ch, value);
        else if (k == "midi_note")
            e.setMidiNote(ch, value);
        else if (auto p = paramByKey(k))
            e.setParam(ch, *p, value);
        else
            return false;
        return true;
    }
    return false;
}

void dumpState(const Engine& e)
{
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        const auto& d = e.distortion(ch);
        const auto& q = e.eq(ch);
        std::printf("c%d tone_gain=%d noise_word=%d drive=%d makeup=%d hold_rate=%d ring_inc=%d "
                    "eq_a=%d eq_b=%d eq_c=%d eq_d=%d target_l=%d target_r=%d\n",
                    ch + 1, e.toneGain(ch), e.noiseWord(ch), d.drive(), d.makeup(), d.holdRate(), d.ringInc(),
                    q.a(), q.b(), q.c(), q.d(), e.output().targetL(ch), e.output().targetR(ch));
    }
}

template <typename T>
void printTable(const char* name, const T& t)
{
    std::printf("%s:", name);
    for (auto v : t)
        std::printf(" %d", int(v));
    std::printf("\n");
}

void dumpTables()
{
    const Tables& t = Tables::get();
    printTable("sine", t.sine);
    printTable("ring_inc", t.ringInc);
    printTable("drive", t.drive);
    printTable("makeup", t.makeup);
    printTable("hold_rate", t.holdRate);
    printTable("shaper", t.shaper);
    printTable("eq_a_lo", t.eqAlo);
    printTable("eq_b_lo", t.eqBlo);
    printTable("eq_a_hi", t.eqAhi);
    printTable("eq_b_hi", t.eqBhi);
    printTable("eq_k", t.eqK);
    printTable("eq_d", t.eqD);
}

int64_t rdI64(const uint8_t* p)
{
    uint64_t v = 0;
    for (int i = 7; i >= 0; --i)
        v = (v << 8) | p[i];
    return int64_t(v);
}
int16_t rdI16(const uint8_t* p) { return int16_t(uint16_t(p[0] | p[1] << 8)); }

// Random values from a file, in draw order; 0 once the file is used up.
class FileRandom final : public ToneRandom
{
public:
    std::vector<int16_t> values;
    size_t next_ = 0, missing = 0;
    int32_t next(int) override
    {
        if (next_ < values.size())
            return values[next_++];
        ++missing;
        return 0;
    }
};
} // namespace

int main(int argc, char** argv)
{
    std::string programPath, bankPath, outPath, injectPath, busPrefix;
    int slot = -1;
    double seconds = -1;
    long frames = -1;
    bool reference = false, wantState = false, noSerialise = false;
    long noiseState = -1;
    double hostRate = 0;
    MasterFx::Settings masterFx;
    std::string randomPath;
    std::vector<std::pair<std::string, int>> settings;
    std::vector<Change> changes;
    std::vector<Hit> hits;
    std::map<std::string, std::string> taps;

    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc)
            {
                std::fprintf(stderr, "missing value after %s\n", a.c_str());
                std::exit(2);
            }
            return argv[++i];
        };
        if (a == "--program")
            programPath = next();
        else if (a == "--bank")
            bankPath = next();
        else if (a == "--slot")
            slot = std::atoi(next().c_str());
        else if (a == "--out")
            outPath = next();
        else if (a == "--seconds")
            seconds = std::atof(next().c_str());
        else if (a == "--frames")
            frames = std::atol(next().c_str());
        else if (a == "--reference")
            reference = true;
        else if (a == "--no-serialise")
            noSerialise = true;
        else if (a == "--noise-state")
            noiseState = std::atol(next().c_str());
        else if (a == "--tone-random")
            randomPath = next();
        else if (a == "--inject")
            injectPath = next();
        else if (a == "--bus-out")
            busPrefix = next();
        else if (a == "--rate")
            hostRate = std::atof(next().c_str());
        else if (a == "--dump-state")
            wantState = true;
        else if (a == "--dump-tables")
        {
            dumpTables();
            return 0;
        }
        else if (a == "--set")
        {
            std::string k;
            int v = 0;
            if (!splitKeyValue(next(), k, v))
            {
                std::fprintf(stderr, "--set needs KEY=VALUE\n");
                return 2;
            }
            if (k == "master_compressor")
                masterFx.compressor = std::clamp(v, 0, 100) / 100.0f;
            else if (k == "master_drive")
                masterFx.drive = std::clamp(v, 0, 100) / 100.0f;
            else if (k == "master_crunch")
                masterFx.crunch = std::clamp(v, 0, 100) / 100.0f;
            else if (k == "master_transients")
                masterFx.transients = (std::clamp(v, 0, 200) - 100) / 100.0f;
            else
                settings.emplace_back(k, v);
        }
        else if (a == "--at")
        {
            const std::string s = next();
            const size_t colon = s.find(':');
            Change c {};
            if (colon == std::string::npos || !splitKeyValue(s.substr(colon + 1), c.key, c.value))
            {
                std::fprintf(stderr, "--at needs FRAME:KEY=VALUE\n");
                return 2;
            }
            c.frame = std::atol(s.substr(0, colon).c_str());
            changes.push_back(c);
        }
        else if (a == "--tap")
        {
            const std::string s = next();
            const size_t eq = s.find('=');
            const std::string name = s.substr(0, eq);
            if (eq == std::string::npos || (name != "sum" && name != "dist" && name != "tail" && name != "eq"))
            {
                std::fprintf(stderr, "--tap needs sum|dist|tail|eq=FILE\n");
                return 2;
            }
            taps[name] = s.substr(eq + 1);
        }
        else if (a == "--hits")
        {
            if (!parseHits(next(), hits))
            {
                std::fprintf(stderr, "bad --hits list (t:ch:vel with ch 1..6, vel 0..127)\n");
                return 2;
            }
        }
        else
        {
            usage();
            return 2;
        }
    }

    Engine engine(reference);
    if (noSerialise)
    {
        RefClocks c;
        c.serialiseEvents = false;
        engine.setReferenceClocks(c);
    }
    if (noiseState >= 0)
        engine.setNoiseState(uint32_t(noiseState));
    FileRandom fileRandom;
    if (!randomPath.empty())
    {
        std::ifstream f(randomPath, std::ios::binary);
        if (!f)
        {
            std::fprintf(stderr, "cannot open %s\n", randomPath.c_str());
            return 1;
        }
        const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        for (size_t i = 0; i + 1 < raw.size(); i += 2)
            fileRandom.values.push_back(rdI16(raw.data() + i));
        engine.setToneRandom(&fileRandom);
    }

    if (!programPath.empty() || !bankPath.empty())
    {
        ProgramResult pr;
        if (!programPath.empty())
            pr = readNd2pFile(programPath);
        else
        {
            BankResult br = readBankFile(bankPath);
            if (!br.ok)
            {
                std::fprintf(stderr, "%s: %s\n", bankPath.c_str(), br.error.c_str());
                return 1;
            }
            for (auto& w : br.warnings)
                std::fprintf(stderr, "warning: %s\n", w.c_str());
            if (slot < 0 || slot > 49 || !br.present[size_t(slot)])
            {
                std::fprintf(stderr, "--slot must name a program in the bank (0..49)\n");
                return 2;
            }
            pr = br.programs[size_t(slot)];
        }
        if (!pr.ok)
        {
            std::fprintf(stderr, "%s\n", pr.error.c_str());
            return 1;
        }
        if (!programPath.empty())
            for (auto& w : pr.warnings)
                std::fprintf(stderr, "warning: %s\n", w.c_str());
        engine.setProgram(pr.program);
        engine.setEchoTempo(pr.program.echoTempo()); // a kit's echo tempo is channel 1's (decision 17)
    }

    for (auto& [k, v] : settings)
        if (!applySetting(engine, k, v))
        {
            std::fprintf(stderr, "unknown key %s\n", k.c_str());
            return 2;
        }
    // The kit is loaded: its waves are selected now, as the reference renderer's program load
    // does. A Wave change scheduled with --at goes through the deferred switch.
    engine.finishWaveSwitches();
    // Scheduled changes are applied while rendering; check their keys now on a scratch engine.
    for (auto& c : changes)
    {
        Engine scratch;
        if (!applySetting(scratch, c.key, c.value))
        {
            std::fprintf(stderr, "unknown key %s\n", c.key.c_str());
            return 2;
        }
    }
    if (wantState)
        dumpState(engine);

    // Tail input injection.
    std::vector<uint8_t> inject;
    constexpr size_t kInjectFrame = 16 * kNumChannels;
    if (!injectPath.empty())
    {
        std::ifstream f(injectPath, std::ios::binary);
        if (!f)
        {
            std::fprintf(stderr, "cannot open %s\n", injectPath.c_str());
            return 1;
        }
        inject.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        if (inject.size() % kInjectFrame != 0)
        {
            std::fprintf(stderr, "%s: size is not a whole number of frames\n", injectPath.c_str());
            return 1;
        }
        if (frames < 0 && seconds < 0)
            frames = long(inject.size() / kInjectFrame);
    }
    if (frames < 0)
        frames = std::lround((seconds < 0 ? 3.5 : seconds) * kFs);

    // Hits start before engine frame ceil(t * Fs) (voice.md 4); in reference mode the voice then
    // waits for the next 16-frame start boundary.
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.t < b.t; });
    size_t nextHit = 0;
    if (outPath.empty() && taps.empty() && busPrefix.empty())
    {
        if (wantState)
            return 0;
        usage();
        return 2;
    }

    std::map<std::string, std::vector<int64_t>> tapData;
    std::vector<int32_t> main;
    std::vector<std::vector<int32_t>> buses(kNumBuses);
    main.reserve(size_t(frames) * 2);

    // The schedule must be in frame order; a stable sort keeps same-frame changes in command order.
    std::stable_sort(changes.begin(), changes.end(), [](const Change& a, const Change& b) { return a.frame < b.frame; });
    size_t nextChange = 0;
    FrameOutput out {};
    FrameTaps ft {};
    TailInput in[kNumChannels];
    for (long f = 0; f < frames; ++f)
    {
        while (nextChange < changes.size() && changes[nextChange].frame <= f)
        {
            applySetting(engine, changes[nextChange].key, changes[nextChange].value);
            ++nextChange;
        }
        while (nextHit < hits.size() && long(std::ceil(hits[nextHit].t * kFs)) <= f)
        {
            engine.noteOn(hits[nextHit].ch - 1, hits[nextHit].vel);
            ++nextHit;
        }
        const TailInput* inj = nullptr;
        if (!inject.empty() && size_t(f + 1) * kInjectFrame <= inject.size())
        {
            const uint8_t* p = inject.data() + size_t(f) * kInjectFrame;
            for (int c = 0; c < kNumChannels; ++c, p += 16)
            {
                in[c].tone = fx::sat40(rdI64(p));
                in[c].noiseTap = rdI16(p + 8);
                in[c].noiseShift = rdI16(p + 10);
                in[c].click = rdI16(p + 12);
            }
            inj = in;
        }
        engine.renderFrame(out, inj, taps.empty() ? nullptr : &ft);
        main.push_back(out[0][0]);
        main.push_back(out[0][1]);
        if (!busPrefix.empty())
            for (int b = 1; b < kNumBuses; ++b)
            {
                buses[size_t(b)].push_back(out[size_t(b)][0]);
                buses[size_t(b)].push_back(out[size_t(b)][1]);
            }
        for (auto& [name, path] : taps)
        {
            const auto& src = name == "sum" ? ft.sum : name == "dist" ? ft.dist : name == "tail" ? ft.tail : ft.eq;
            auto& dst = tapData[name];
            dst.insert(dst.end(), src.begin(), src.end());
        }
    }

    if (fileRandom.missing)
        std::fprintf(stderr, "warning: %zu random values more than %s holds (0 used)\n", fileRandom.missing, randomPath.c_str());
    engine.setToneRandom(nullptr);
    const std::string comment = std::string("Syd Drums syd-render") + (reference ? " (reference mode)" : "")
                                + ". Fs = 78 MHz / 2048 = 38085.9375 Hz";
    if (masterFx.any() && hostRate <= 0)
    {
        std::fprintf(stderr, "the master effects need --rate\n");
        return 2;
    }
    if (hostRate > 0)
    {
        // as the plugin: the resampler, then the master effects on the main output
        Resampler rs;
        rs.setup(hostRate, 2);
        const int64_t n = int64_t(main.size() / 2) * rs.ratioL() / rs.ratioM();
        std::vector<float> host(static_cast<size_t>(n) * 2);
        std::vector<float> l(static_cast<size_t>(n)), r(static_cast<size_t>(n));
        size_t frame = 0;
        constexpr float scale = 1.0f / 2147483648.0f;
        for (int64_t k = 0; k < n; ++k)
        {
            while (rs.framesPushed() < rs.framesNeeded())
            {
                float v[2] = { 0, 0 };
                if (frame < main.size() / 2)
                {
                    v[0] = float(main[2 * frame]) * scale;
                    v[1] = float(main[2 * frame + 1]) * scale;
                }
                ++frame;
                rs.push(v);
            }
            float s2[2];
            rs.pull(s2);
            l[size_t(k)] = s2[0];
            r[size_t(k)] = s2[1];
        }
        MasterFx fxm;
        fxm.prepare(rs.hostRate());
        fxm.set(masterFx);
        for (int64_t at = 0; at < n; at += 512)
            fxm.process(l.data() + at, r.data() + at, int(std::min<int64_t>(512, n - at)));
        for (int64_t k = 0; k < n; ++k)
        {
            host[size_t(2 * k)] = l[size_t(k)];
            host[size_t(2 * k + 1)] = r[size_t(k)];
        }
        if (!outPath.empty() && !writeWavFloat(outPath, host, rs.hostRate(), "Syd Drums syd-render, resampled"))
        {
            std::fprintf(stderr, "cannot write %s\n", outPath.c_str());
            return 1;
        }
    }
    else if (!outPath.empty() && !writeWav32(outPath, main, 38086, comment))
    {
        std::fprintf(stderr, "cannot write %s\n", outPath.c_str());
        return 1;
    }
    if (!busPrefix.empty())
        for (int b = 1; b < kNumBuses; ++b)
            if (!writeWav32(busPrefix + std::to_string(b) + ".wav", buses[size_t(b)], 38086, comment + ", OUT " + std::to_string(b)))
            {
                std::fprintf(stderr, "cannot write %s%d.wav\n", busPrefix.c_str(), b);
                return 1;
            }
    for (auto& [name, path] : taps)
    {
        std::ofstream f(path, std::ios::binary);
        for (int64_t v : tapData[name])
        {
            uint8_t b[8];
            for (int i = 0; i < 8; ++i)
                b[i] = uint8_t(uint64_t(v) >> (8 * i));
            f.write(reinterpret_cast<const char*>(b), 8);
        }
        if (!f)
        {
            std::fprintf(stderr, "cannot write %s\n", path.c_str());
            return 1;
        }
    }
    return 0;
}
