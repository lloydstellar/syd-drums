// Tone section: shared pitch block, dispatch, strike and merge (docs/spec/tone-common.md).
#include "Tone.h"

#include "Tables.h"
#include "ToneMath.h"

#include <utility>

namespace syd
{
using namespace fx;
using namespace tm;

// ------------------------------------------------------------------------------ random values

XorShiftRandom::XorShiftRandom()
{
    for (int c = 0; c < 6; ++c)
        x_[size_t(c)] = 0x12345678u + uint32_t(c + 1) * 0x9E3779B9u;
}

int32_t XorShiftRandom::next(int ch)
{
    uint32_t& x = x_[size_t(ch < 0 || ch > 5 ? 0 : ch)];
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return int16_t(x >> 16);
}

// ------------------------------------------------------------------------- merge and strike

int32_t tm::merge(int32_t N, int32_t O, uint16_t& theta, int32_t cap, bool full)
{
    const auto& S = Tables::get().sine;
    int32_t d = u16(N - O);
    if (d & 0x8000)
        d = u16(~d);
    const int32_t m2 = s16(N + O - d);
    const int32_t ts = s16(theta);
    const int64_t h = full ? (int64_t(ts) * 65535) >> 16 : (int64_t(ts) * 32768) >> 16;
    const int j = u16(int32_t(h)) >> 6;
    int32_t c = S[size_t(512 + j)];
    if (c < 0)
        c = ~c;
    int32_t A = rs(sat40(P(m2, c) + W(s16(d))));
    if (!(A < s16(cap)))
        A = s16(cap);
    if (A == 0)
        A = 1;
    const int32_t y = qmul(O, S[theta >> 5]);
    const int32_t r = divf(y, A);
    const Acc acc = W(ToneTables::get().asin[size_t(512 + (r >> 6))]);
    if (!full && !(O > 260))
    {
        theta = u16(rs(acc));
        return A;
    }
    const int32_t t3 = ts < 0 ? ~ts : ts;
    if (t3 >= 16384)
        theta = u16(rs(sat40(W(acc < 0 ? -32768 : 32767) - acc)));
    else
        theta = u16(rs(acc));
    return A;
}

void tm::strike(int32_t v, int32_t p, Acc wt, Env32& Pe, Env32& De, int32_t& n, uint16_t& theta, int32_t cap)
{
    const int32_t h = v >> 1;
    const int32_t v2 = rsh(P(h, h), -1);
    Acc A = shr(P(p, v2), -1);
    const int32_t num = rsh(A, 2);
    A = sat40(A + wt);
    const int32_t den = rsh(A, 2);
    const int32_t C = rsh(shc(sat40(shr(W(Pe.hi()), -1) + W(De.hi())), n), 2);
    const int32_t N = merge(den, C, theta, cap, false);
    const int32_t q = divf(num, den);
    const Acc qn = P(q, N);
    Pe.setHi(rsh(qn, -1));
    De.setHi(rsh(sat40(W(N) - qn), -2));
    n = 0;
}

// --------------------------------------------------------------------------------- channel

ToneChannel::ToneChannel()
{
    model_ = toneModelOfCode(s_.code);
    // power-on words of the partial bank's unwritten entries (tone-partials.md 5), for H1 and
    // the 16-partial bank alike
    for (int j = 0; j < 16; ++j)
    {
        bk.tidx[j] = bk.tlo[j] = 50;
        bk.rdec[j] = bk.rlo[j] = 0x7FFFFFFFu;
    }
    bkPark_ = bk;
    selectModel(model_);
    enterModel();
    setChainWords();
    setBendWords();
    kTime_ = ToneTables::get().bendCoef[size_t(s_.bendTime)];
    recompute(kAll); // the INIT settings applied, as a program load does
}

void ToneChannel::set(const ToneSettings& n, int touched)
{
    const ToneSettings old = s_;
    // A Wave write only starts the deferred switch; the model and its words change at the switch
    // (tone-common.md 2.1). Everything else acts at once.
    const bool waveWrite = n.code != targetCode() || (touched & kTouchWave);
    s_ = n;
    s_.code = old.code;
    if (n.decLo != 0)
        decLoIndex_ = n.decLo - 1;
    if (waveWrite)
        beginSwitch(n.code, kRefSwitchTicks, false);
    if (n.spectra != old.spectra || (touched & kSpectra))
        setChainWords();
    // C3's bend limit depends on the pitch: the Pitch handler re-applies it too
    if (n.bend != old.bend || (touched & kTouchBend) || (s_.code == 34 && (n.pitch != old.pitch || (touched & kPitch))))
        setBendWords();
    kTime_ = ToneTables::get().bendCoef[size_t(n.bendTime)];
    punchD_ = n.punch == 4 ? 32767 : (n.punch == 5 ? -16384 : 0);
    // The parameter handlers call the model's recompute only for these (tone-common.md 10):
    // Decay, Dec Lo (not OFF), Timbre and Timb Dec rebuild the decrements; Decay type, Dec Lo
    // OFF, Timb Env and Punch only write their words (checked on the reference).
    int what = touched & (kDecay | kTimbre | kSpectra | kPitch);
    if (n.decay != old.decay || (n.decLo != old.decLo && n.decLo != 0) || n.timbre != old.timbre || n.timbDec != old.timbDec)
        what |= kDecay;
    if (n.timbre != old.timbre || n.timbEnv != old.timbEnv || n.timbDec != old.timbDec)
        what |= kTimbre;
    if (n.spectra != old.spectra)
        what |= kSpectra;
    if (n.pitch != old.pitch)
        what |= kPitch;
    if (what)
        recompute(what);
}

// ------------------------------------------------------------------------ wave switch (2.1)

void ToneChannel::beginSwitch(int code, int count, bool holdRelease)
{
    kill(model_); // the old model's exit: the fast release of a choke
    pendingCode_ = code;
    countdown_ = count;
    holdRelease_ = holdRelease;
}

void ToneChannel::changeWave(int code, int count, bool holdRelease) { beginSwitch(code, count, holdRelease); }

void ToneChannel::waveTick()
{
    if (countdown_ > 0 && --countdown_ == 0 && pendingCode_ >= 0)
        switchNow();
}

void ToneChannel::finishWaveSwitch()
{
    if (pendingCode_ >= 0)
        switchNow();
}

void ToneChannel::switchNow()
{
    s_.code = pendingCode_;
    pendingCode_ = -1;
    countdown_ = 0;
    holdRelease_ = false;
    selectModel(toneModelOfCode(s_.code));
    enterModel();
    setChainWords();
    setBendWords();
    recompute(kAll);
}

void ToneChannel::selectModel(ToneModel m)
{
    model_ = m;
    const auto ai = [](ToneModel x) { return size_t(x) - size_t(ToneModel::A1); };
    if (m <= ToneModel::A6 && m != anOwner_)
    {
        anPark_[ai(anOwner_)] = an;
        an = anPark_[ai(m)];
        anOwner_ = m;
    }
    if ((m == ToneModel::H1 || m == ToneModel::Bank) && m != bkOwner_)
    {
        std::swap(bk, bkPark_);
        bkOwner_ = m;
    }
}

int ToneChannel::touchedBy(Param p, int value)
{
    switch (p)
    {
    case Param::ToneWave: return kTouchWave;
    case Param::ToneBend: return kTouchBend;
    case Param::ToneSpectra: return kSpectra;
    case Param::TonePitch: return kPitch;
    case Param::ToneTimbre:
    case Param::ToneTimbDec: return kDecay | kTimbre;
    case Param::ToneTimbEnv: return kTimbre;
    case Param::ToneDecay: return kDecay;
    case Param::ToneDecLo: return value != 0 ? kDecay : 0;
    default: return 0;
    }
}

void ToneChannel::setGain(int32_t g) { G_ = g; }

int32_t ToneChannel::pamt() const
{
    static const int32_t kPamt[6] = { 0, 6759, 16384, 32767, 0, 0 };
    return kPamt[s_.punch < 0 || s_.punch > 5 ? 0 : s_.punch];
}

int32_t ToneChannel::loTime() const { return decLoIndex_ < 0 ? 0 : Tables::get().expIndex[size_t(decLoIndex_)]; }

uint32_t ToneChannel::loRate() const { return decLoIndex_ < 0 ? 0x7FFFFFFFu : uint32_t(Tables::get().linSlope[size_t(decLoIndex_)]); }

void ToneChannel::decLoWeights(int32_t v)
{
    if (s_.decLo == 0)
    {
        wHi_ = 32767;
        wLo_ = 0;
        return;
    }
    int32_t x = s16(v - 8192);
    if (x < 0)
        x = 0;
    x = rsh(P(x, 21845), -1);
    wHi_ = qmul(x, x);
    wLo_ = s16(32767 - wHi_);
}

int32_t ToneChannel::blockExponent() const
{
    switch (model_)
    {
    case ToneModel::T1: return tb.n;
    case ToneModel::Ring: return rg.n;
    case ToneModel::FmChain: return fc.n;
    case ToneModel::FmStack: return fs.n;
    case ToneModel::Cymbal: return cy.n;
    case ToneModel::H1:
    case ToneModel::Bank: return bk.n;
    default: return an.n;
    }
}

// ------------------------------------------------------------------------------ pitch block

int32_t ToneChannel::pitchIndex() const
{
    const int32_t i = s_.pitch + offset_;
    return i < 0 ? 0 : (i > 255 ? 255 : i);
}

// Bend pseudo-float with the family rules (tone-common.md 3.4), at a Bend or wave change.
void ToneChannel::setBendWords()
{
    const auto& T = ToneTables::get();
    PFloat b = T.bend[size_t(s_.bend)];
    if (model_ == ToneModel::Cymbal && b.m > 0)
        b = pfMul(b, { 0, 528 });
    if (s_.code == 34)
    {
        const int32_t lim = T.c3Limit[size_t(s_.pitch)]; // the Pitch parameter, without the chromatic offset
        if (lim >= 0 && sat40(W(lim) - shc(W(b.m), b.e)) < 0)
            b = { 0, lim };
    }
    bend_ = b;
}

// Spectra terms and frequency steps of the increment chain (tone-common.md 3.3).
void ToneChannel::setChainWords()
{
    const auto& T = ToneTables::get();
    switch (model_)
    {
    case ToneModel::T1:
        S1_ = T.shift[size_t(s_.spectra)];
        T2_ = 0;
        a_[1] = 32767;
        break;
    case ToneModel::Ring:
    {
        const int16_t* a = ringSteps(s_.code);
        S1_ = T2_ = 0;
        for (int k = 1; k <= 9; ++k)
            a_[size_t(k)] = a[k];
        break;
    }
    case ToneModel::Cymbal:
    {
        const int16_t* a = cymbalSteps(s_.code);
        S1_ = T2_ = 0;
        for (int k = 1; k <= 5; ++k)
            a_[size_t(k)] = a[k];
        break;
    }
    case ToneModel::H1:
    case ToneModel::Bank:
    {
        const BankWave& w = bankWave(s_.code);
        S1_ = w.kind == 1 ? T.shift[size_t(s_.spectra)] : 0;
        T2_ = w.kind == 2 ? T.stretch[size_t(s_.spectra)] : 0;
        for (int k = 1; k < w.n; ++k)
            a_[size_t(k)] = w.a[k];
        break;
    }
    default:
        break; // single-oscillator families only use inc_0
    }
}

void ToneChannel::computeIncrements()
{
    const auto& T = ToneTables::get();
    const int table = model_ == ToneModel::Cymbal ? 1 : (s_.code == 34 ? 2 : 0);
    const int32_t b = T.baseInc[size_t(table)][size_t(pitchIndex())];
    int32_t s = cb_ + bend_.e - 10;
    if (s > 16)
        s = 16;
    Acc A = sat40(shc(P(Be_, b), s) + W(b));
    const int32_t f0 = rs(A);
    A = sat40(A + P(f0, Pp_));
    if (A < 0)
        A = 0;
    inc_[0] = rs(A);
    A = sat40(A + P(b, a_[1]));
    int32_t u = rs(A);
    u = rsh(P(S1_, u), -5);
    A = sat40(A + W(u));
    u = rs(A);
    A = sat40(A + P(T2_, u));
    inc_[1] = A < 0 ? 0 : rs(A);
    for (int k = 2; k < 16; ++k)
    {
        A = sat40(A + P(u, a_[size_t(k)]));
        u = rs(A);
        A = sat40(A + P(T2_, u));
        inc_[size_t(k)] = A < 0 ? 0 : rs(A);
    }
}

// Bend envelope test and fresh increments at a hit (tone-common.md 3.5, 14).
void ToneChannel::hitPitch(int32_t v)
{
    const int32_t cur = lsr(int32_t(eb_ >> 16), cb_);
    if (v >= s16(cur))
    {
        eb_ = (uint32_t(uint16_t(v)) << 16) | (eb_ & 0xFFFF);
        cb_ = 0;
    }
    Be_ = qmul(bend_.m, s16(int32_t(eb_ >> 16)));
    computeIncrements();
}

void ToneChannel::tickF32()
{
    Env32 e { eb_ };
    expStep(e, kTime_);
    eb_ = e.v;
    punchCount_ -= inc_[0];
    if (punchCount_ < 0)
        punchCount_ = 0;
    Pp_ = punchCount_ != 0 ? qmul(punchD_, v4_) : 0;
    Be_ = qmul(bend_.m, s16(int32_t(eb_ >> 16)));
    computeIncrements();
}

// --------------------------------------------------------------------------------- dispatch

void ToneChannel::trigger(int32_t v, ToneRandom& rnd, int ch)
{
    lastV_ = v;
    v4_ = qsq(qsq(v));
    punchCount_ = (s_.punch == 4 || s_.punch == 5) ? 2048 : 0;
    Pp_ = punchCount_ != 0 ? qmul(punchD_, v4_) : 0;
    switch (model_)
    {
    case ToneModel::T1: hitTBridge(v); break;
    case ToneModel::Ring: hitRing(v, rnd, ch); break;
    case ToneModel::FmChain:
    case ToneModel::FmStack: hitFm(v, rnd, ch); break;
    case ToneModel::Cymbal: hitCymbal(v); break;
    case ToneModel::H1:
    case ToneModel::Bank: hitBank(v, rnd, ch); break;
    default: hitAnalog(v); break;
    }
    hitPitch(v);
}

Acc ToneChannel::process()
{
    switch (model_)
    {
    case ToneModel::T1: out_ = processTBridge(); break;
    case ToneModel::Ring: out_ = processRing(); break;
    case ToneModel::FmChain: out_ = processFmChain(); break;
    case ToneModel::FmStack: out_ = processFmStack(); break;
    case ToneModel::Cymbal: out_ = processCymbal(); break;
    case ToneModel::H1:
    case ToneModel::Bank: out_ = processBank(); break;
    default: out_ = processAnalog(); break;
    }
    return out_;
}

void ToneChannel::tickF2()
{
    switch (model_)
    {
    case ToneModel::T1: tickTBridgeF2(); break;
    case ToneModel::FmChain:
    case ToneModel::FmStack: tickFmF2(); break;
    case ToneModel::H1: tickBankF2F4(); break;
    case ToneModel::Ring:
    case ToneModel::Cymbal:
    case ToneModel::Bank: break;
    default: tickAnalogF2(); break;
    }
}

void ToneChannel::tickF4()
{
    switch (model_)
    {
    case ToneModel::Ring: tickRingF4(); break;
    case ToneModel::Cymbal: tickCymbalF4(); break;
    case ToneModel::Bank: tickBankF2F4(); break;
    case ToneModel::A5:
    {
        // highpass coefficients from inc0 (tone-analog.md 7)
        const int32_t w4 = rsh(W(inc_[0]), -1);
        int32_t w5 = rsh(P(w4, 22446), -1);
        w5 = qsq(w5);
        const int32_t w = rs(sat40(shr(P(w4, 26214), -1) + P(w5, w5)));
        const int32_t C = rs(sat40(shr(W(16384), -1) + P(w4, -32768)));
        an.hpC = C;
        an.hpCn = s16(~C);
        an.hpD = qmul(s16(w + C), C);
        break;
    }
    default: break;
    }
}

void ToneChannel::tickF16()
{
    switch (model_)
    {
    case ToneModel::T1: tickTBridgeF16(); break;
    case ToneModel::A2:
    case ToneModel::A3:
    case ToneModel::A4:
    case ToneModel::A5:
    case ToneModel::A6: tickAnalogF16(); break;
    default: break;
    }
}

void ToneChannel::tickF256()
{
    if (cb_ < 16 && s16(int32_t(eb_ >> 16)) < 16384)
    {
        eb_ = (uint32_t(u16(int32_t(eb_ >> 16) << 1)) << 16) | (eb_ & 0xFFFF);
        ++cb_;
    }
    switch (model_)
    {
    case ToneModel::T1:
    {
        TBridge& t = tb;
        if (t.n < 16 && t.P.hi() < 16384 && t.D0.hi() < 16384 && t.D1.hi() < 16384)
        {
            t.Pdec = dbl32(t.Pdec);
            t.D0dec = dbl32(t.D0dec);
            t.D1dec = dbl32(t.D1dec);
            t.P.setHi(t.P.hi() << 1);
            t.D0.setHi(t.D0.hi() << 1);
            t.D1.setHi(t.D1.hi() << 1);
            ++t.n;
        }
        break;
    }
    case ToneModel::Ring:
    {
        Ring& r = rg;
        if (r.n >= 16 || r.lp[0] >= 16384) // the first lowpass state is checked too
            break;
        for (const auto& a : r.A)
            if (a.hi() >= 16384)
                return;
        r.Pdec = dbl32(r.Pdec);
        for (auto& d : r.dec)
            d = dbl32(d);
        r.P.setHi(r.P.hi() << 1);
        for (auto& a : r.A)
            a.setHi(a.hi() << 1);
        for (auto& s : r.lp)
            s = s16(s << 1);
        ++r.n;
        break;
    }
    case ToneModel::FmChain:
    {
        FmChain& f = fc;
        if (s_.decayType == 0 && f.n < 16 && f.A1.hi() < 16384 && f.A2.hi() < 16384)
        {
            f.r1 = dbl32(f.r1);
            f.A1.setHi(f.A1.hi() << 1);
            f.A2.setHi(f.A2.hi() << 1);
            ++f.n;
        }
        break;
    }
    case ToneModel::FmStack:
    {
        FmStack& f = fs;
        if (s_.decayType != 0 || f.n >= 16)
            break;
        for (int k = 0; k < 3; ++k)
            if (f.A1[k].hi() >= 16384 || f.A2[k].hi() >= 16384)
                return;
        for (int k = 0; k < 3; ++k)
        {
            f.r1[k] = dbl32(f.r1[k]);
            f.A1[k].setHi(f.A1[k].hi() << 1);
            f.A2[k].setHi(f.A2[k].hi() << 1);
        }
        ++f.n;
        break;
    }
    case ToneModel::Cymbal:
    {
        Cymbal& c = cy;
        if (c.n < 16 && c.A.hi() < 16384)
        {
            c.A.setHi(c.A.hi() << 1);
            for (auto& s : c.lp)
                s = s16(s << 1);
            for (int32_t* s : { &c.tp, &c.z, &c.w, &c.p, &c.q, &c.r, &c.v })
                *s = s16(*s << 1);
            c.rate <<= 1;
            ++c.n;
        }
        break;
    }
    case ToneModel::H1:
    case ToneModel::Bank:
    {
        Bank& b = bk;
        const int words = model_ == ToneModel::H1 ? 2 : 16;
        if (b.n >= 16 || b.P.hi() >= 16384)
            break;
        for (int j = 0; j < words; ++j)
            if (b.A[j].hi() >= 16384)
                return;
        b.Pdec = dbl32(b.Pdec);
        for (auto& d : b.lin)
            d = dbl32(d);
        b.P.setHi(b.P.hi() << 1);
        for (auto& a : b.A)
            a.setHi(a.hi() << 1);
        ++b.n;
        break;
    }
    default: tickAnalogF256(); break;
    }
}

void ToneChannel::kill(ToneModel m)
{
    constexpr uint32_t kLin = 0x00800000u;
    constexpr int32_t kExp = 1024;
    switch (m)
    {
    case ToneModel::T1:
        tb.Pdec = tb.D0dec = tb.D1dec = kLin;
        tb.E0 = tb.E1 = kExp;
        break;
    case ToneModel::Ring:
        rg.Pdec = kLin;
        for (auto& d : rg.dec)
            d = kLin;
        rg.Ecoef = kExp;
        break;
    case ToneModel::FmChain:
        fc.r1 = fc.r2 = kLin;
        fc.kexp = kExp;
        break;
    case ToneModel::FmStack:
        for (int k = 0; k < 3; ++k)
            fs.r1[k] = fs.r2[k] = kLin;
        fs.kexp = kExp;
        break;
    case ToneModel::Cymbal:
        cy.rate = kLin;
        cy.kexp = kExp;
        break;
    case ToneModel::H1:
    case ToneModel::Bank:
        bk.Pdec = kLin;
        for (int j = 0; j < 16; ++j)
        {
            bk.lin[j] = kLin;
            bk.expc[j] = kExp;
        }
        break;
    default:
        an.Pdec = an.Ddec = kLin;
        an.Ecoef = kExp;
        break;
    }
}

void ToneChannel::choke()
{
    // Every model on the channel gets its kill routine (tone-common.md 10). Only the selected
    // one sounds; the parked states get new decrements when they are selected again.
    for (ToneModel m : { ToneModel::A1, ToneModel::T1, ToneModel::Ring, ToneModel::FmChain, ToneModel::FmStack, ToneModel::Cymbal,
                         ToneModel::Bank })
        kill(m);
}

// Entry into a model at a wave switch (tone-common.md 2.1): it clears its amplitudes (and their
// fraction words) and its timbre envelope; the FM models also reset their oscillator phases.
// Everything else keeps the value the model had when it was last selected on this channel.
void ToneChannel::enterModel()
{
    switch (model_)
    {
    case ToneModel::A1:
        an.P = an.D = Env32 {};
        break;
    case ToneModel::A2:
    case ToneModel::A3:
    case ToneModel::A4:
    case ToneModel::A5:
    case ToneModel::A6:
        an.P = an.D = an.e = Env32 {};
        break;
    case ToneModel::T1: tb.P = tb.D0 = tb.D1 = Env32 {}; break;
    case ToneModel::Ring:
        rg.P = rg.e = Env32 {};
        for (auto& a : rg.A)
            a = Env32 {};
        break;
    case ToneModel::FmChain:
        fc.A1 = fc.A2 = fc.e = Env32 {};
        fc.ph1 = fc.ph2 = fc.ph3 = 0;
        break;
    case ToneModel::FmStack:
        for (int k = 0; k < 3; ++k)
        {
            fs.A1[k] = fs.A2[k] = Env32 {};
            fs.phm[k] = fs.phc[k] = 0;
        }
        fs.e = Env32 {};
        break;
    case ToneModel::Cymbal: cy.A = cy.e = Env32 {}; break;
    case ToneModel::H1: bk.P = bk.A[0] = bk.A[1] = Env32 {}; break;
    case ToneModel::Bank:
        bk.P = Env32 {};
        for (auto& a : bk.A)
            a = Env32 {};
        break;
    }
}

void ToneChannel::recompute(int what)
{
    switch (model_)
    {
    case ToneModel::T1: recomputeTBridge(what); break;
    case ToneModel::Ring: recomputeRing(what); break;
    case ToneModel::FmChain:
    case ToneModel::FmStack: recomputeFm(what); break;
    case ToneModel::Cymbal: recomputeCymbal(what); break;
    case ToneModel::H1:
    case ToneModel::Bank: recomputeBank(what); break;
    default: recomputeAnalog(what); break;
    }
    if (holdRelease_)
        kill(model_); // normal mode: an edit while the switch is pending keeps the fade going
}
} // namespace syd
