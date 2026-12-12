// T-bridge t1 and ring waves r1, r2 (docs/spec/tone-tbridge-ring.md).
#include "Tables.h"
#include "Tone.h"
#include "ToneMath.h"

namespace syd
{
using namespace fx;
using namespace tm;

namespace
{
// Four one-pole lowpass sections with 16-bit states (tone-analog.md 5).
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

inline uint32_t capRate(uint32_t r) { return r > 9021634u ? 9021634u : r; }
} // namespace

// ------------------------------------------------------------------------------------- t1

void ToneChannel::recomputeTBridge(int what)
{
    if (!(what & kDecay))
        return;
    const auto& T = Tables::get();
    const auto& TT = ToneTables::get();
    TBridge& t = tb;
    const int d = s_.decay;
    const uint32_t LSd = uint32_t(T.linSlope[size_t(d)]), LSl = loRate();
    const int32_t XId = T.expIndex[size_t(d)], XIl = loTime();
    t.Pdec = store32(mul32(uint32_t(TT.punchRate[size_t(d)]) >> 1, t.P0));
    t.D0dec = store32(sat40(mul32(LSd >> 1, qmul(wHi_, t.D00)) + mul32(LSl, qmul(wLo_, t.D00))));
    t.E0 = interp(T.expCoef, rs(sat40(P(wHi_, XId) + P(wLo_, XIl))));

    PFloat rt { -1, 16384 }, rr { -1, 16384 };
    for (int i = 0; i < 4; ++i)
    {
        rt = pfMul(TT.timbDecT[size_t(s_.timbDec)], rt);
        rr = pfMul(TT.timbDecR[size_t(s_.timbDec)], rr);
    }
    auto floor8 = [](int32_t x) { return x > 8 ? x : 8; };
    const int32_t t1 = floor8(pfApply(rt, XId)), tl1 = floor8(pfApply(rt, XIl));
    const uint32_t r1 = capRate(uint32_t(u16(pfApply(rr, int32_t(((LSd >> 1) >> 9) & 0xFFFF)))) << 9);
    const uint32_t rl1 = capRate(uint32_t(u16(pfApply(rr, int32_t((LSl >> 9) & 0xFFFF)))) << 9);
    t.D1dec = store32(sat40(mul32(r1, qmul(wHi_, t.D10)) + mul32(rl1, qmul(wLo_, t.D10))));
    t.E1 = interp(T.expCoef, rs(sat40(P(wHi_, t1) + P(wLo_, tl1))));
}

Acc ToneChannel::processTBridge()
{
    const auto& S = Tables::get().sine;
    TBridge& t = tb;
    const int32_t m0 = t.m[0], m1 = t.m[1];
    t.m[0] = ts(P(m0, t.c[0]));
    t.m[1] = ts(P(m1, t.c[1]));
    const int32_t i0 = rs(sat40(Acc(4) * inc_[0] * uint16_t(m0) + W(inc_[0])));
    const int32_t i1 = rs(sat40(Acc(4) * inc_[1] * uint16_t(m1) + W(inc_[1])));
    const int32_t s0 = interp(S, t.ph[0]);
    t.ph[0] = u16(t.ph[0] + i0);
    const int32_t s1 = interp(S, t.ph[1]);
    t.ph[1] = u16(t.ph[1] + i1);
    Acc a = sat40(shr(P(s0, t.P.hi()), -1) + P(s0, t.D0.hi()));
    a = sat40(a + P(s1, t.D1.hi()));
    a = shr(shc(a, t.n), 3);
    return shr(mulA(a, G_), -2);
}

void ToneChannel::tickTBridgeF2()
{
    TBridge& t = tb;
    linStep(t.P, t.Pdec);
    Env32* D[2] = { &t.D0, &t.D1 };
    const uint32_t dec[2] = { t.D0dec, t.D1dec };
    const int32_t ec[2] = { t.E0, t.E1 };
    for (int k = 0; k < 2; ++k)
    {
        if (t.hold[k] != 0)
        {
            t.hold[k] = u16(t.hold[k] - 1);
            continue;
        }
        if (s_.decayType != 0)
            linStep(*D[k], dec[k]);
        else
            expStep(*D[k], ec[k]);
    }
}

void ToneChannel::tickTBridgeF16()
{
    TBridge& t = tb;
    for (int k = 0; k < 2; ++k)
    {
        const uint32_t inc = uint16_t(inc_[size_t(k)]);
        t.period[k] = inc ? int32_t(65535u / inc) : 65535;
        t.c[k] = envPeakFactor(t.period[k] >> 1);
    }
}

void ToneChannel::hitTBridge(int32_t v)
{
    const auto& TT = ToneTables::get();
    TBridge& t = tb;
    const int32_t k = qmul(rs(sat40(W(lin(s_.timbre)) + P(lin(s_.timbEnv), v))), 50);
    t.w0 = TT.xfade0[size_t(k)];
    t.w1 = TT.xfade1[size_t(k)];
    t.m[0] = t.m[1] = 32767;
    t.hold[0] = t.period[0];
    t.hold[1] = t.period[1];
    decLoWeights(v);
    const int32_t p = pamt();
    const int32_t h = v >> 1;
    const int n = t.n;
    const int32_t cap = rsh(sat40(P(32767, t.w0) + P(p, 32767) + P(p, 32767)), 2);
    int32_t n0 = t.n;
    strike(v, p, P(t.w0, h), t.P, t.D0, n0, t.ph[0], cap);
    const int32_t N = rs(P(t.w1, h));
    t.D1.setHi(merge(N, lsr(t.D1.hi(), n), t.ph[1], 32767, false));
    t.n = 0;
    t.P0 = t.P.hi();
    t.D00 = t.D0.hi();
    t.D10 = t.D1.hi();
    recomputeTBridge(kDecay);
}

// ---------------------------------------------------------------------------------- r1, r2

void ToneChannel::recomputeRing(int what)
{
    if (!(what & kDecay))
        return;
    const auto& T = Tables::get();
    Ring& r = rg;
    const int d = s_.decay;
    const uint32_t LSd = uint32_t(T.linSlope[size_t(d)]), LSl = loRate();
    r.Pdec = store32(mul32(uint32_t(ToneTables::get().punchRate[size_t(d)]), r.P0));
    for (int k = 0; k < 10; ++k)
        r.dec[k] = store32(sat40(mul32(LSd, qmul(wHi_, r.g0[k])) + mul32(LSl, qmul(wLo_, r.g0[k]))));
    r.Ecoef = interp(T.expCoef, rsh(sat40(P(wHi_, T.expIndex[size_t(d)]) + P(wLo_, loTime())), 1));
}

Acc ToneChannel::processRing()
{
    const auto& S = Tables::get().sine;
    Ring& r = rg;
    Acc a = 0;
    for (int k = 0; k < 10; ++k)
    {
        const int32_t s = S[r.ph[k] >> 5];
        r.ph[k] = u16(r.ph[k] + inc_[size_t(k)]);
        if (k < 2)
            a = sat40(a + P(s, r.P.hi()) + P(s, r.P.hi()));
        a = sat40(a + P(s, r.A[k].hi()));
    }
    const int32_t im = rsh(P(ToneTables::get().ringRatio[size_t(s_.spectra)], inc_[0]), -4);
    const int32_t sm = S[r.phm >> 5];
    r.phm = u16(r.phm + im);
    int32_t x = rsh(a, 4);
    a = sat40(P(x, 16384) + P(sm, x));
    x = rsh(a, -1);
    a = shc(lp4(r.lp, x, r.a, r.b), r.n);
    return shr(mulA(a, G_), -1);
}

void ToneChannel::tickRingF4()
{
    const auto& T = Tables::get();
    Ring& r = rg;
    linStep(r.P, r.Pdec);
    if (r.decaying)
        expStep(r.e, T.expCoef[size_t(rs(P(T.expIndex[size_t(s_.timbDec)], 1024)))]);
    else
    {
        const int32_t e = u16(r.e.hi() + 3441);
        if (e >= u16(r.peak))
        {
            r.e.setHi(r.peak);
            r.decaying = true;
        }
        else
            r.e.setHi(e);
    }
    int32_t base = lin2(s_.timbre) + ToneTables::get().track[size_t(s_.pitch)];
    if (base > 32767)
        base = 32767;
    const int32_t g = rs(sat40(W(base) + P(r.e.hi(), lin2(s_.timbEnv))));
    r.b = g;
    r.a = s16(32767 - g);
    if (s_.decayType != 0)
        for (int k = 0; k < 10; ++k)
            linStep(r.A[k], r.dec[k]);
    else
        for (int k = 0; k < 10; ++k)
            expStep(r.A[k], r.Ecoef);
}

void ToneChannel::hitRing(int32_t v, ToneRandom& rnd, int ch)
{
    Ring& r = rg;
    const int32_t J = s16(32767 - asr(32767, r.n));
    r.w[0] = 32767;
    for (int k = 1; k < 10; ++k)
    {
        const int32_t q = qmul(k == 1 ? J >> 1 : J, rnd.next(ch));
        r.w[k] = rsh(P(s16((q >> 1) + 16384), 32767), -1);
    }
    decLoWeights(v);
    const int32_t e = r.e.hi();
    r.peak = v >= e ? v : rs(sat40(W(e) + (W(v) >> 2)));
    r.decaying = false;
    const int32_t p = pamt();
    const int32_t h = v >> 1;
    const int n = r.n;
    const int32_t cap = rsh(sat40(P(32767, r.w[0]) + P(p, 32767) + P(p, 32767)), 2);
    int32_t n0 = r.n;
    strike(v, p, P(r.w[0], h), r.P, r.A[0], n0, r.ph[0], cap);
    r.P0 = r.P.hi();
    r.g0[0] = r.A[0].hi();
    for (int k = 1; k < 10; ++k)
    {
        const int32_t A = merge(rs(P(r.w[k], h)), lsr(r.A[k].hi(), n), r.ph[k], 32767, true);
        r.A[k].setHi(A);
        r.g0[k] = A;
    }
    for (auto& s : r.lp)
        s = asr(s, n);
    r.n = 0;
    recomputeRing(kDecay);
}
} // namespace syd
