// Analog family A1..A6 (docs/spec/tone-analog.md).
#include "Tables.h"
#include "Tone.h"
#include "ToneMath.h"

namespace syd
{
using namespace fx;
using namespace tm;

namespace
{
// Corrected saw of phase p (section 4): edge correction from the reciprocal y and shift sh.
inline int32_t saw(uint16_t p, int32_t y, int32_t sh)
{
    const int32_t t = rsh(P(y, s16(p)), -sh);
    const int32_t w = s16(32767 - t);
    const int32_t q = qmul(w, w);
    const int32_t s = s16(p + 32768);
    return s < 0 ? s16(s + q) : s16(s - q);
}

// Corrected triangle of phase p with increment x (section 4), as an accumulator.
inline Acc triangle(uint16_t p, int32_t x, int32_t y, int32_t sh)
{
    const int32_t t = rsh(P(y, s16(p)), -sh);
    int32_t w = s16(32767 - t);
    const int32_t q = qmul(w, w);
    const int32_t u = rsh(P(y, s16(p + 32768)), -sh);
    w = s16(32767 - u);
    const int32_t r = rs(sat40(W(q) - P(w, w)));
    const int32_t c = qmul(r, x);
    Acc a = W(s16(p));
    if (a < 0)
        a = -a;
    a = sat40(a + (W(-32768) >> 1));
    return sat40(a + W(c));
}

// Four one-pole lowpass sections with 16-bit states; returns the last accumulator.
inline Acc lp4(int32_t (&s)[4], int32_t x, int32_t a, int32_t b)
{
    Acc acc = 0;
    for (auto& st : s)
    {
        acc = sat40(P(st, a) + P(x, b));
        st = rs(acc);
        x = st;
    }
    return acc;
}

// The same with 32-bit states (A3).
inline Acc lp4x32(uint32_t (&s)[4], Acc in, int32_t a, int32_t b)
{
    for (auto& st : s)
    {
        in = sat40(mulA(in, b) + mul32(st, a));
        st = store32(in);
    }
    return in;
}

// Edge-correction reciprocal of an increment (section 4).
inline void reciprocal(int32_t x, int32_t num, int32_t& y, int32_t& sh)
{
    sh = nsb(x);
    int32_t xs = u16(x << sh);
    if (xs == 0)
        xs = 1;
    const int64_t q = int64_t(num) * 32768 / s16(xs);
    y = s16(int32_t(q));
}

inline uint32_t hiMul(uint32_t a, uint32_t b) { return (a * b) >> 16; }
} // namespace

void ToneChannel::recomputeAnalog(int what)
{
    if (!(what & kDecay))
        return; // the timbre and detune words are read from the settings directly
    const auto& T = Tables::get();
    Analog& A = an;
    const int d = s_.decay, l = decLoIndex_;
    A.Pdec = store32(mul32(uint32_t(ToneTables::get().punchRate[size_t(d)]) >> 1, A.P0));
    A.Ddec = store32(sat40(mul32(uint32_t(T.linSlope[size_t(d)]) >> 1, qmul(wHi_, A.D0))
                           + mul32(uint32_t(T.linSlope[size_t(l)]) >> 1, qmul(wLo_, A.D0))));
    A.Ecoef = interp(T.expCoef, rs(sat40(P(wHi_, T.expIndex[size_t(d)]) + P(wLo_, T.expIndex[size_t(l)]))));
}

// Words that the model reads every tick but that follow parameters directly.
namespace
{
struct AnalogWords
{
    int32_t base, ev, ct, dt, target, pw;
};
AnalogWords analogWords(const ToneSettings& s)
{
    const auto& T = Tables::get();
    const auto& TT = ToneTables::get();
    AnalogWords w;
    w.base = lin2(s.timbre) + TT.track[size_t(s.pitch)];
    if (w.base > 32767)
        w.base = 32767;
    w.ev = lin2(s.timbEnv);
    w.ct = T.expCoef[size_t(rs(P(T.expIndex[size_t(s.timbDec)], 1024)) >> 1)];
    w.dt = TT.detune[size_t(s.spectra)];
    w.target = s.spectra == 50 ? 32767 : 16384;
    w.pw = s.spectra == 0 ? 32767 : 328 * (100 - s.spectra);
    return w;
}
} // namespace

Acc ToneChannel::processAnalog()
{
    Analog& A = an;
    const int32_t inc0 = inc_[0];
    switch (model_)
    {
    case ToneModel::A1:
    {
        const int32_t s = interp(Tables::get().sine, A.ph0);
        A.ph0 = u16(A.ph0 + inc0);
        Acc a = sat40(shr(P(s, A.P.hi()), -1) + P(s, A.D.hi()));
        a = shr(shc(a, A.n), 2);
        return shr(mulA(a, G_), -2);
    }
    case ToneModel::A2:
    {
        const int32_t dt = ToneTables::get().detune[size_t(s_.spectra)];
        A.ph0 = u16(A.ph0 + inc0);
        const Acc t0 = triangle(A.ph0, inc0, A.y[0], A.sh[0]);
        const int32_t inc1 = rsh(P(inc0, dt), -3);
        A.ph1 = u16(A.ph1 + inc1);
        const Acc t1 = triangle(A.ph1, inc1, A.y[1], A.sh[1]);
        Acc a = sat40(P(rs(t1), s16(32767 - A.m)) + P(rs(t0), A.m));
        int32_t x = rsh(a, -1);
        a = sat40(shr(P(x, A.P.hi()), -1) + P(x, A.D.hi()));
        x = rsh(a, 2);
        a = shc(lp4(A.lp, x, A.a, A.b), A.n);
        return shr(mulA(a, qmul(23198, G_)), -2);
    }
    case ToneModel::A3:
    {
        const int32_t dt = ToneTables::get().detune[size_t(s_.spectra)];
        const int32_t inc1 = rsh(P(inc0, dt), -3);
        A.ph0 = u16(A.ph0 + inc0);
        const int32_t s0 = saw(A.ph0, A.y[0], A.sh[0]);
        A.ph1 = u16(A.ph1 + inc1);
        const int32_t s1 = saw(A.ph1, A.y[1], A.sh[1]);
        Acc a = sat40(P(A.m, s0) + P(s1, s16(32767 - A.m)));
        const int32_t x = rsh(a, 1);
        a = sat40(shr(P(x, A.P.hi()), -1) + P(x, A.D.hi()));
        a = shr(a, 2);
        a = lp4x32(A.lp32, a, A.a, A.b);
        return shr(mulA(a, G_), -2);
    }
    case ToneModel::A4:
    case ToneModel::A5:
    {
        const bool a5 = model_ == ToneModel::A5;
        const int32_t dt = ToneTables::get().detune[size_t(s_.spectra)];
        const int32_t m1 = s16(32767 - A.m);
        A.ph0 = u16(A.ph0 + inc0);
        Acc a = -P(saw(A.ph0, A.y[0], A.sh[0]), A.m);
        a = sat40(a + P(saw(u16(A.ph0 + (a5 ? 33948 : 32768)), A.y[0], A.sh[0]), A.m));
        const int32_t inc1 = rsh(P(inc0, dt), -3);
        A.ph1 = u16(A.ph1 + inc1);
        a = sat40(a - P(saw(A.ph1, A.y[1], A.sh[1]), m1));
        a = sat40(a + P(saw(u16(A.ph1 + (a5 ? 34367 : 32768)), A.y[1], A.sh[1]), m1));
        int32_t x = rsh(a, 2);
        a = sat40(shr(P(x, A.P.hi()), -1) + P(x, A.D.hi()));
        if (!a5)
        {
            x = rsh(a, 1);
            a = shc(lp4(A.lp, x, A.a, A.b), A.n);
            return shr(mulA(a, qmul(23198, G_)), -2);
        }
        x = rsh(a, 2);
        a = lp4(A.lp, x, A.a, A.b);
        const int32_t xo = A.hpIn;
        const int32_t xi = rsh(a, -2);
        A.hpIn = xi;
        const int32_t y1o = A.hpY1, y2o = A.hpY2;
        a = sat40(sat40(P(xo, A.hpCn) + P(xi, A.hpC)) - P(y1o, A.hpD));
        A.hpY1 = rs(a);
        a = sat40(sat40(P(y1o, A.hpCn) + P(A.hpY1, A.hpC)) - P(y2o, A.hpD));
        A.hpY2 = rs(a);
        return shr(mulA(shc(a, A.n), G_), -1);
    }
    case ToneModel::A6:
    default:
    {
        const int32_t pw = s_.spectra == 0 ? 32767 : 328 * (100 - s_.spectra);
        A.ph0 = u16(A.ph0 + inc0);
        const int32_t sA = saw(A.ph0, A.y[0], A.sh[0]);
        const int32_t sB = saw(u16(A.ph0 + pw), A.y[0], A.sh[0]);
        Acc a = sat40(W(sB) - W(sA));
        int32_t x = rsh(a, 1);
        a = sat40(shr(P(x, A.P.hi()), -1) + P(x, A.D.hi()));
        x = rsh(a, 2);
        a = shc(lp4(A.lp, x, A.a, A.b), A.n);
        return shr(mulA(a, qmul(23198, G_)), -2);
    }
    }
}

void ToneChannel::tickAnalogF2()
{
    Analog& A = an;
    linStep(A.P, A.Pdec);
    if (model_ != ToneModel::A1)
    {
        const AnalogWords w = analogWords(s_);
        if (A.decaying)
            expStep(A.e, w.ct);
        else
        {
            const int32_t pk = model_ == ToneModel::A3 ? A.D0 : A.peak;
            const int32_t e = u16(A.e.hi() + 1721);
            if (e >= u16(pk))
            {
                A.e.setHi(pk);
                A.decaying = true;
            }
            else
                A.e.setHi(e);
        }
        const int32_t g = rs(sat40(W(w.base) + P(A.e.hi(), w.ev)));
        A.b = g;
        A.a = s16(32767 - g);
    }
    if (s_.decayType != 0)
        linStep(A.D, A.Ddec);
    else
        expStep(A.D, A.Ecoef);
}

void ToneChannel::tickAnalogF16()
{
    Analog& A = an;
    const int32_t num = model_ == ToneModel::A2 ? 8192 : 16384;
    reciprocal(inc_[0], num, A.y[0], A.sh[0]);
    if (model_ == ToneModel::A6)
        return;
    const AnalogWords w = analogWords(s_);
    reciprocal(rsh(P(inc_[0], w.dt), -3), num, A.y[1], A.sh[1]);
    A.m = rs(sat40(P(w.target, 256) + P(A.m, 32511)));
}

void ToneChannel::tickAnalogF256()
{
    Analog& A = an;
    if (model_ == ToneModel::A3)
        return;
    const bool lmodeRuns = model_ == ToneModel::A4 || model_ == ToneModel::A5;
    if ((s_.decayType != 0 && !lmodeRuns) || A.n >= 16 || A.P.hi() >= 16384 || A.D.hi() >= 16384)
        return;
    A.Pdec = dbl32(A.Pdec);
    if (lmodeRuns)
        A.Ddec = dbl32(A.Ddec);
    A.P.setHi(A.P.hi() << 1);
    A.D.setHi(A.D.hi() << 1);
    if (model_ != ToneModel::A1)
        for (auto& s : A.lp)
            s = s16(s << 1);
    if (model_ == ToneModel::A5)
    {
        A.hpIn = s16(A.hpIn << 1);
        A.hpY1 = s16(A.hpY1 << 1);
        A.hpY2 = s16(A.hpY2 << 1);
    }
    ++A.n;
}

void ToneChannel::hitAnalog(int32_t v)
{
    Analog& A = an;
    const int32_t p = pamt();
    decLoWeights(v);
    if (model_ == ToneModel::A1)
    {
        const int32_t cap = rsh(sat40(W(32767) + P(p, 32767) + P(p, 32767)), 2);
        strike(v, p, W(v >> 1), A.P, A.D, A.n, A.ph0, cap);
        A.P0 = A.P.hi();
        A.D0 = A.D.hi();
        recomputeAnalog(kDecay);
        return;
    }

    // 1. timbre envelope towards the new peak
    const int32_t e = A.e.hi();
    const int32_t peak = v >= e ? v : rs(sat40(W(e) + (W(v) >> 2)));
    A.peak = peak;
    if (model_ == ToneModel::A3)
        A.e.setHi(peak);
    else
        A.decaying = false;

    // 2. and 3. amplitudes and the old/new levels for the phase rule
    const bool a3 = model_ == ToneModel::A3;
    const int n = a3 ? 0 : A.n;
    const int32_t Dc = a3 ? A.D.hi() : lsr(A.D.hi(), n);
    const int32_t Pc = a3 ? A.P.hi() : lsr(A.P.hi(), n);
    const int32_t Pold = A.P.hi();
    int32_t oldL, newL;
    if (v >= Dc)
    {
        A.D.setHi(v);
        A.P.setHi(qmul(v, p));
        oldL = rsh(sat40(shr(P(Pc, p), -1) + W(Dc)), 2);
        newL = rsh(sat40(shr(P(v, p), -1) + W(v)), 2);
    }
    else
    {
        const int32_t D = rs(sat40(W(Dc) + (W(v) >> 2)));
        A.D.setHi(D);
        A.P.setHi(qmul(D, p));
        oldL = rsh(sat40(shc(shr(W(Pold), -1), n) + W(Dc)), 2);
        newL = rsh(sat40(shr(P(D, p), -1) + W(D)), 2);
    }
    A.P0 = A.P.hi();
    A.D0 = A.D.hi();

    // 4. filter states follow the block exponent
    if (!a3)
    {
        for (auto& s : A.lp)
            s = asr(s, n);
        if (model_ == ToneModel::A5)
        {
            A.hpIn = asr(A.hpIn, n);
            A.hpY1 = asr(A.hpY1, n);
            A.hpY2 = asr(A.hpY2, n);
        }
        A.n = 0;
    }

    // 5. phase rule
    const uint32_t k = u16(2 * divf(oldL, newL));
    switch (model_)
    {
    case ToneModel::A3:
        if (newL > oldL)
            for (uint16_t* ph : { &A.ph0, &A.ph1 })
            {
                const uint32_t q = *ph;
                *ph = q < 32768 ? u16(32768 - int32_t(hiMul(32768 - q, k))) : u16(32768 + int32_t(hiMul(q - 32768, k)));
            }
        break;
    case ToneModel::A2:
        if (oldL == 0)
            A.ph0 = A.ph1 = 16384;
        else if (newL > oldL)
        {
            uint32_t c = s16(A.ph0) < 0 ? 49152 : 16384;
            A.ph0 = u16(int32_t(c + hiMul(k, A.ph0) - hiMul(k, c)));
            uint32_t p1 = A.ph1;
            if (s16(A.ph0) >= 0)
            {
                c = 16384;
                if (s16(int32_t(p1)) < 0)
                    p1 = u16(~p1);
            }
            else
            {
                c = 49152;
                if (s16(int32_t(p1)) >= 0)
                    p1 = u16(~p1);
            }
            A.ph1 = u16(int32_t(c + hiMul(k, p1) - hiMul(k, c)));
        }
        break;
    case ToneModel::A6:
        if (oldL <= 1040)
            A.ph0 = 0;
        break;
    default: break;
    }
    recomputeAnalog(kDecay);
}
} // namespace syd
