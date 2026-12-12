// Noise path: the noise generator (docs/spec/noise.md 2), and per channel the noise envelope
// (envelopes.md), the VCA and the noise filter with its coefficient update (noise.md 3 to 5).
//
// Envelope and filter live in one class because they share work: every envelope segment end runs
// the filter coefficient update, and envelope renormalisation rescales the filter states.
#pragma once

#include "Fixed.h"
#include "Params.h"

#include <array>
#include <cstdint>

namespace syd
{
// The generators (noise.md 2). The shared stream is the original's; the six independent streams
// serve the Independent Noise option. All seven step once per frame whatever the option says, so
// switching the option never reseeds anything.
class NoiseSource
{
public:
    NoiseSource();

    void step();
    // Channel noise word (ch 0..5), signed Q15, formed from the state after the last step.
    int32_t word(int ch, bool independent) const;

    uint32_t state() const { return shared_; }
    void setState(uint32_t s) { shared_ = s; } // for the comparison with the reference

    static uint32_t next(uint32_t s) { return 196314165u * s + 907633515u; }

private:
    uint32_t shared_ = 0;
    std::array<uint32_t, kNumChannels> own_ {};
};

// Noise envelope modes (Atk Mode stored value): 0 = Ad, 1..3 = LFO1..3, 4..12 = CLP1..9.
enum class EnvDecayType : int { Exp = 0, Lin = 1, Gate = 2 };

// The hit-shaping settings of the noise envelope (the parameter block's inputs).
struct NoiseEnvSettings
{
    int mode = 0;
    int attack = 0;
    int decay = 25;
    int decayType = 0;
    int decLo = 0; // stored value: 0 = OFF, n = table index n - 1
};

// One filter section's state words (noise.md 4.3).
struct FilterSection
{
    int32_t lp = 0, d1 = 0, d2 = 0, hp = 0, bp = 0;
};

class NoiseChannel
{
public:
    NoiseChannel();

    // ---- filter parameters (live). setFilterType changes topology and FIR switches at once.
    void setFilterType(FilterType t);
    void setFilterFreq(int f);
    void setFilterRes(int r);
    void setFilterEnv(int stored); // the amount word; the engine decides when (hit or live)
    void setNoiseWord(int32_t n2); // N = 2n from the mix law (Tail.h, mix::noiseWord)

    // ---- envelope parameter block (section 4). `liveEdit` applies the reference mode's
    // behaviour on a sounding note (envelopes.md 11) after the rebuild.
    void setEnvSettings(const NoiseEnvSettings& s, bool liveEdit);

    // ---- events
    // Trigger with velocity v (Q15). An echo repeat during a running attack is ignored.
    void trigger(int32_t v, bool echo);
    // Mute group choke (envelopes.md 10).
    void choke();

    // ---- per frame: VCA and filter with the channel noise word; returns the output tap word.
    int32_t process(int32_t noiseWord);

    // ---- task groups
    void tick();          // Fs/2: envelope step, segment end
    void gateAndUpdate(); // Fs/32: gate countdown, then coefficient update
    void renormUp();      // Fs/256

    // ---- state, read by the engine (tail), the tests and the comparison tools
    int32_t tap() const { return tap_; }
    int32_t shift() const { return sh_; }
    int32_t mantissa() const { return int16_t(V_ >> 16); }

    struct EnvState
    {
        uint32_t V;
        int32_t sh, k, c, thr, gate, cycles, peak, target;
    };
    EnvState envState() const { return { V_, sh_, k_, c_, thr_, gate_, cycles_, peak_, target_ }; }
    struct PerNote
    {
        int32_t lin, hold, kd, bstep, ncyc, pfac;
    };
    const PerNote& perNote() const { return note_; }
    int32_t weightDecay() const { return wD_; }
    int32_t weightDecLo() const { return wL_; }

    const FilterSection& section1() const { return s1_; }
    const FilterSection& section2() const { return s2_; }
    int32_t kf() const { return kf_; }
    int32_t kq() const { return kq_; }
    int32_t gain() const { return G_; }
    int32_t vcaOut() const { return vca_; }
    FilterType filterType() const { return type_; }
    bool twoSections() const { return type_ == FilterType::LP24 || type_ == FilterType::BP12 || type_ >= FilterType::HP24; }

private:
    // Parameter block (envelopes.md 4): Decay / Dec Lo pairs.
    struct Block
    {
        int32_t S = 0;              // rise slope (32-bit)
        int32_t XD = 0, XL = 0;     // exp index
        int32_t LD = 0, LL = 0;     // linear slope (32-bit)
        int32_t HD = -1, HL = -1;   // hold
        int32_t Kt = 0, Ct = 0;     // tail coefficient and slope (LFO/CLP)
        int32_t YD = 0, YL = 0;     // cycles
        int32_t QD = 0, QL = 0;     // peak factor count
        int32_t BD = 0, BL = 0;     // peak step
    };

    void rebuildBlock();
    void computePerNote();
    void segmentEnd();
    void renormDown();
    void updateCoefs();
    void updateQw();
    void step(FilterSection& s, int32_t x);

    // filter parameters and derived control words
    FilterType type_ = FilterType::LP12;
    int freq_ = 25, res_ = 0;
    int32_t base_ = 0, amt_ = 0, g20_ = 0, R_ = 0, Qw_ = 0, N_ = 0;
    int32_t z1_ = -32768, z2_ = -32768, scale_ = 32767, offset_ = 0;
    int32_t kf_ = 0, kq_ = 0, G_ = 0;
    FilterSection s1_, s2_;
    int32_t vca_ = 0, tap_ = 0;

    // envelope
    NoiseEnvSettings set_;
    int decLoIndex_ = 0; // last Dec Lo table index; kept when Dec Lo is switched OFF
    Block blk_;
    PerNote note_ { 0, 0, 0, 0, 0, 32768 };
    int32_t wD_ = 0, wL_ = 0;
    uint32_t V_ = 0;
    int32_t sh_ = 0, k_ = 0, c_ = 0, thr_ = 0, gate_ = 0, cycles_ = 0, peak_ = 0, target_ = 0; // all 0 at creation
};
} // namespace syd
