// The tone section of one channel (docs/spec/tone-common.md and the family files tone-*.md).
//
// One ToneChannel holds the shared pitch block (base increment, bend envelope, pitch punch, the
// increment chain) and the state of every model; only the model of the selected wave runs. Each
// model keeps its own state while another one is selected (tone-common.md 2.1): A1 to A6 and H1
// have their own copy of the analog and partial-bank state.
// Per sample the engine calls process(); the task groups of the frame grid call the tick
// functions; a note start calls trigger(). Model dispatch is a switch, no virtual calls.
#pragma once

#include "Fixed.h"
#include "Params.h"
#include "ToneTables.h"

#include <array>
#include <cstddef>
#include <cstdint>

using std::size_t;

namespace syd
{
// Per-hit random values for the waves with random variation (tone-common.md 11). The engine uses
// its own xorshift generator per channel; tests and the comparison with the reference install
// another source to feed known values. Called only at note starts, never per sample.
class ToneRandom
{
public:
    virtual ~ToneRandom() = default;
    virtual int32_t next(int ch) = 0; // signed 16-bit value
};

class XorShiftRandom final : public ToneRandom
{
public:
    XorShiftRandom();
    int32_t next(int ch) override;

private:
    std::array<uint32_t, 6> x_ {};
};

// The tone parameters as stored in a program (tone-common.md 1). code = the wave code (0..39,
// not the host list index).
struct ToneSettings
{
    int code = 7;
    int spectra = 50, timbre = 0, timbEnv = 25, timbDec = 25, punch = 0;
    int decayType = 0, decay = 25, decLo = 0, pitch = 120, bend = 50, bendTime = 25;
};

class ToneChannel
{
public:
    // What changed, for recompute() and set(): the parameter handlers of the original only
    // rebuild the words that depend on the parameter, and the decrements only for some of them.
    enum : int { kDecay = 1, kTimbre = 2, kSpectra = 4, kPitch = 8, kAll = 15, kTouchWave = 16, kTouchBend = 32 };

    ToneChannel();

    // New settings. Recomputes the derived words that depend on what changed; a sounding note
    // follows at once (live edit, tone-common.md 10). A new wave (or a Wave write, kTouchWave)
    // starts the deferred switch of tone-common.md 2.1: the current model gets its fast release
    // now and the new model is selected after kRefSwitchTicks calls of waveTick(). Until then
    // settings().code stays the current wave.
    void set(const ToneSettings& s, int touched = 0);

    // ---- deferred wave switch (tone-common.md 2.1)
    static constexpr int kRefSwitchTicks = 5;        // wave clock ticks in reference mode
    static constexpr int kNormalSwitchFrames = 1016; // frames in normal mode (26.7 ms)
    // Normal mode: start a switch to wave `code` that completes after `count` waveTick() calls.
    // With holdRelease, a recompute while the switch is pending keeps the old model's release.
    void changeWave(int code, int count, bool holdRelease);
    void waveTick();                      // one step of the countdown; the switch at 0
    void finishWaveSwitch();              // complete a pending switch now
    bool switchPending() const { return pendingCode_ >= 0; }
    int targetCode() const { return pendingCode_ >= 0 ? pendingCode_ : s_.code; }
    // In reference mode a parameter handler acts even when the value does not change: the
    // engine passes touchedBy(p, value) as `touched` for the parameter it wrote.
    static int touchedBy(Param p, int value);
    const ToneSettings& settings() const { return s_; }
    void setGain(int32_t g); // Mix tone gain word G (tone-common.md 9), read every sample
    void setPitchOffset(int32_t o) { offset_ = o; } // chromatic offset in half semitones

    // Note start with velocity v (Q15, after the curve). rnd supplies the random values.
    void trigger(int32_t v, ToneRandom& rnd, int ch);
    void choke(); // mute group: fast release (tone-common.md 10)

    // Per sample: the tone accumulator for the tail (Mix tone gain applied).
    fx::Acc process();

    // Task groups (tone-common.md 14).
    void tickF2();
    void tickF4();
    void tickF16();
    void tickF32();
    void tickF256();

    // ---- state, for tests and the comparison tools
    ToneModel model() const { return model_; }
    int32_t increment(int k) const { return inc_[size_t(k)]; }
    int32_t blockExponent() const;
    fx::Acc lastOutput() const { return out_; }
    struct PitchState
    {
        int32_t eb, eblo, cb, Be, punchCount, Pp, bendE, bendM;
    };
    PitchState pitchState() const { return { int32_t(eb_ >> 16), int32_t(eb_ & 0xFFFF), cb_, Be_, punchCount_, Pp_, bend_.e, bend_.m }; }

    // ---- model state (public for the comparison tools; the engine only uses the calls above)
    struct Env32 // 32-bit envelope value (hi:lo) with its helpers
    {
        uint32_t v = 0;
        int32_t hi() const { return int16_t(v >> 16); }
        uint32_t hiU() const { return v >> 16; }
        void setHi(int32_t h) { v = (uint32_t(uint16_t(h)) << 16) | (v & 0xFFFF); }
    };

    struct Analog // A1..A6 (tone-analog.md)
    {
        Env32 P, D;
        uint32_t Pdec = 0, Ddec = 0;
        int32_t Ecoef = 0, P0 = 0, D0 = 0, n = 0;
        Env32 e;            // timbre envelope
        int32_t peak = 0;   // timbre envelope peak
        bool decaying = false; // false: attack towards peak
        int32_t lp[4] {};   // 16-bit lowpass states
        uint32_t lp32[4] {}; // A3 32-bit states
        int32_t a = 0, b = 0; // lowpass coefficients 32767 - g, g
        uint16_t ph0 = 0, ph1 = 0;
        int32_t y[2] {}, sh[2] {}; // edge-correction reciprocals and shifts
        int32_t m = 0;      // oscillator mix weight
        int32_t hpIn = 0, hpY1 = 0, hpY2 = 0, hpC = 0, hpCn = 0, hpD = 0; // A5 highpass
    };

    struct TBridge // t1 (tone-tbridge-ring.md 4)
    {
        Env32 P, D0, D1;
        uint32_t Pdec = 0, D0dec = 0, D1dec = 0;
        int32_t E0 = 0, E1 = 0; // exponential coefficients
        int32_t P0 = 0, D00 = 0, D10 = 0, n = 0;
        int32_t m[2] {}, c[2] {}, period[2] {}, hold[2] {};
        uint16_t ph[2] {};
        int32_t w0 = 0, w1 = 0;
    };

    struct Ring // r1, r2 (tone-tbridge-ring.md 5)
    {
        Env32 P;
        Env32 A[10];
        uint32_t Pdec = 0, dec[10] {};
        int32_t Ecoef = 0, P0 = 0, g0[10] {}, n = 0;
        Env32 e;
        int32_t peak = 0;
        bool decaying = false;
        int32_t lp[4] {}, a = 0, b = 0;
        uint16_t ph[10] {}, phm = 0;
        int32_t w[10] {};
    };

    struct FmChain // F1, F5, F6 (tone-fm.md 3)
    {
        Env32 A1, A2, e;
        uint32_t r1 = 0, r2 = 0;
        int32_t kexp = 0, A1i = 0, A2i = 0, n = 0;
        uint16_t ph1 = 0, ph2 = 0, ph3 = 0;
        int32_t z = 0; // DC blocker state
    };

    struct FmStack // F2, F3, F4, C3 (tone-fm.md 4)
    {
        Env32 A1[3], A2[3], e;
        uint32_t r1[3] {}, r2[3] {};
        int32_t kexp = 0, A1i[3] {}, A2i[3] {}, n = 0;
        uint16_t phm[3] {}, phc[3] {};
        int32_t wv[3] {};
    };

    struct Cymbal // C1, C2 (tone-cymbal.md)
    {
        Env32 A, e;
        uint32_t rate = 0;
        int32_t kexp = 0, Ai = 0, n = 0;
        uint16_t ph[6] { 7, 1229, 2351, 3433, 4567, 5669 };
        int32_t lp[4] {}, a = 0, b = 0;
        int32_t p = 0, q = 0, r = 0, v = 0, t = 0, tp = 0, z = 0, w = 0;
    };

    struct Bank // H1 and the 16-partial bank (tone-partials.md)
    {
        Env32 P;
        Env32 A[16]; // [0] = body of partial 0, [k] = partial k
        uint32_t Pdec = 0, lin[16] {};
        int32_t expc[16] {};
        int32_t g[17] {}; // reference values: g[0] punch, g[1] body, g[k + 1] partial k
        int32_t n = 0;
        uint16_t ph[16] {};
        int32_t S[16] {}; // strike levels of the last hit
        // per-partial time words (section 5), entry 0 = body
        int32_t tidx[16] {}, tlo[16] {};
        uint32_t rdec[16] {}, rlo[16] {};
        int32_t K = 0; // open count
    };

    Analog an;
    TBridge tb;
    Ring rg;
    FmChain fc;
    FmStack fs;
    Cymbal cy;
    Bank bk;

private:
    // pitch block (tone-common.md 3)
    int32_t pitchIndex() const;
    void computeIncrements();
    void setBendWords();
    void setChainWords();
    void hitPitch(int32_t v);

    // per model
    void beginSwitch(int code, int count, bool holdRelease);
    void switchNow();
    void selectModel(ToneModel m); // park the old model's state, bring in the new one's
    void kill(ToneModel m);        // fast release of one model (tone-common.md 10)
    void enterModel();
    void recompute(int what); // control words and decrements of the current model
    void decLoWeights(int32_t v);
    int32_t pamt() const;   // Punch level Pamt (tone-common 5.1)
    // Dec Lo table words of the last non-OFF setting (power-on: time 0, rate 2^31 - 1)
    int32_t loTime() const;
    uint32_t loRate() const;

    fx::Acc processAnalog();
    void tickAnalogF2();
    void tickAnalogF16();
    void tickAnalogF256();
    void hitAnalog(int32_t v);
    void recomputeAnalog(int what);

    fx::Acc processTBridge();
    void tickTBridgeF2();
    void tickTBridgeF16();
    void hitTBridge(int32_t v);
    void recomputeTBridge(int what);

    fx::Acc processRing();
    void tickRingF4();
    void hitRing(int32_t v, ToneRandom& rnd, int ch);
    void recomputeRing(int what);

    fx::Acc processFmChain();
    fx::Acc processFmStack();
    void tickFmF2();
    void hitFm(int32_t v, ToneRandom& rnd, int ch);
    void recomputeFm(int what);

    fx::Acc processCymbal();
    void tickCymbalF4();
    void hitCymbal(int32_t v);
    void recomputeCymbal(int what);

    fx::Acc processBank();
    void tickBankF2F4();
    void hitBank(int32_t v, ToneRandom& rnd, int ch);
    void recomputeBank(int what);
    void bankTimeWords();

    ToneSettings s_;
    ToneModel model_ = ToneModel::Bank;
    int32_t G_ = 0, offset_ = 0;
    fx::Acc out_ = 0;

    // pitch block
    PFloat bend_;
    int32_t kTime_ = 0;
    uint32_t eb_ = 0; // bend envelope (eb : eblo)
    int32_t cb_ = 0, Be_ = 0;
    int32_t punchCount_ = 0, punchD_ = 0, v4_ = 0, Pp_ = 0;
    int32_t S1_ = 0, T2_ = 0;
    std::array<int32_t, 16> a_ {}; // chain steps a_1..a_15 at [1..15]; keep old values (P4)
    std::array<int32_t, 16> inc_ {};

    // shared words
    int32_t wHi_ = 0, wLo_ = 0; // Dec Lo weights of the last hit (power-on: both 0)
    int decLoIndex_ = -1;           // last non-OFF Dec Lo table index, -1 = never set
    int32_t lastV_ = 0;

    // deferred wave switch and the parked model states
    int pendingCode_ = -1, countdown_ = 0;
    bool holdRelease_ = false;
    ToneModel anOwner_ = ToneModel::A1;  // the analog model whose state is in `an`
    ToneModel bkOwner_ = ToneModel::Bank; // H1 or Bank, whose state is in `bk`
    std::array<Analog, 6> anPark_ {};    // A1..A6, used while another model owns `an`
    Bank bkPark_ {};                     // the partial-bank model that does not own `bk`
};
} // namespace syd
