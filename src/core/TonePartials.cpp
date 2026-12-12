// Partial bank: H1 and the 16-partial waves H2..H7, P1..P4, d1..d11 (docs/spec/tone-partials.md).
#include "Tables.h"
#include "Tone.h"
#include "ToneMath.h"

#include <cmath>

namespace syd
{
using namespace fx;
using namespace tm;

namespace
{
constexpr int32_t kTimeFloor = 205;
constexpr uint32_t kRateCap = 9021634;

inline uint32_t capRate(uint32_t r) { return r > kRateCap ? kRateCap : r; }
inline int32_t floorTime(int32_t t) { return t > kTimeFloor ? t : kTimeFloor; }

// Upper-partial linear rate from a rate word through the factor rr (section 5, with the mask).
inline uint32_t scaledRate(PFloat rr, uint32_t r) { return capRate(uint32_t(u16(pfApply(rr, int32_t((r >> 9) & 0xFFFF)))) << 9); }
} // namespace

// Per-partial time words (section 5); recomputed whenever a decay or timbre word changes.
void ToneChannel::bankTimeWords()
{
    const auto& T = Tables::get();
    const auto& TT = ToneTables::get();
    Bank& b = bk;
    const int d = s_.decay;
    const int32_t T0 = T.expIndex[size_t(d)], TL = loTime();
    const uint32_t R0 = uint32_t(T.linSlope[size_t(d)]), RL = loRate();
    const PFloat fT = TT.timbDecT[size_t(s_.timbDec)], fR = TT.timbDecR[size_t(s_.timbDec)];
    PFloat rt { -1, 16384 }, rr { -1, 16384 };

    if (model_ == ToneModel::H1)
    {
        for (int i = 0; i < 4; ++i)
        {
            rt = pfMul(fT, rt);
            rr = pfMul(fR, rr);
        }
        b.tidx[0] = T0;
        b.tlo[0] = TL;
        b.rdec[0] = R0 >> 1;
        b.rlo[0] = RL;
        b.tidx[1] = floorTime(pfApply(rt, T0));
        b.tlo[1] = floorTime(pfApply(rt, TL));
        b.rdec[1] = scaledRate(rr, R0 >> 1);
        b.rlo[1] = scaledRate(rr, RL);
        return;
    }

    const BankWave& w = bankWave(s_.code);
    const int open = qmul(w.n - 1, s_.timbre >= 50 ? 32767 : int32_t(std::nearbyint(655.36 * s_.timbre)));
    b.K = open;
    b.tidx[0] = T0;
    b.tlo[0] = TL;
    b.rdec[0] = R0;
    b.rlo[0] = RL;
    for (int k = 1; k < w.n; ++k)
    {
        if (k <= open)
        {
            b.tidx[k] = floorTime(T0);
            b.tlo[k] = floorTime(TL);
            b.rdec[k] = capRate(R0);
            b.rlo[k] = capRate(RL);
        }
        else
        {
            rt = pfMul(fT, rt);
            rr = pfMul(fR, rr);
            b.tidx[k] = floorTime(pfApply(rt, T0));
            b.tlo[k] = floorTime(pfApply(rt, TL));
            b.rdec[k] = scaledRate(rr, R0);
            b.rlo[k] = scaledRate(rr, RL);
        }
    }
    // entries N..15 keep their old words (P4, section 5)
}

void ToneChannel::recomputeBank(int what)
{
    if (!(what & kDecay))
        return;
    bankTimeWords();
    const auto& T = Tables::get();
    Bank& b = bk;
    const bool h1 = model_ == ToneModel::H1;
    uint32_t pr = uint32_t(ToneTables::get().punchRate[size_t(s_.decay)]);
    if (h1)
        pr >>= 1;
    b.Pdec = store32(mul32(pr, b.g[0]));
    const int words = h1 ? 2 : 16;
    for (int j = 0; j < words; ++j)
    {
        const int32_t g = b.g[j + 1];
        b.lin[j] = store32(sat40(mul32(b.rdec[j], qmul(wHi_, g)) + mul32(b.rlo[j], qmul(wLo_, g))));
        const Acc x = sat40(P(wHi_, b.tidx[j]) + P(wLo_, b.tlo[j]));
        b.expc[j] = interp(T.expCoef, h1 ? rs(x) : rsh(x, 1));
    }
}

Acc ToneChannel::processBank()
{
    const auto& S = Tables::get().sine;
    Bank& b = bk;
    const int32_t s0 = interp(S, b.ph[0]);
    Acc a = shr(P(s0, b.P.hi()), -1) + P(s0, b.A[0].hi());
    if (model_ == ToneModel::H1)
    {
        const int32_t s1 = interp(S, b.ph[1]);
        b.ph[0] = u16(b.ph[0] + inc_[0]);
        b.ph[1] = u16(b.ph[1] + inc_[1]);
        a = sat40(a + P(s1, b.A[1].hi()));
        a = shr(shc(a, b.n), 3);
        return shr(mulA(a, G_), -3);
    }
    for (int k = 1; k < 16; ++k)
        a += P(S[b.ph[k] >> 5], b.A[k].hi());
    a = sat40(a);
    for (int k = 0; k < 16; ++k)
        b.ph[k] = u16(b.ph[k] + inc_[size_t(k)]);
    a = shr(shc(a, b.n), bankWave(s_.code).w1 + 4);
    return shr(mulA(a, G_), -4);
}

void ToneChannel::tickBankF2F4()
{
    Bank& b = bk;
    linStep(b.P, b.Pdec);
    const int words = model_ == ToneModel::H1 ? 2 : 16;
    if (s_.decayType != 0)
        for (int j = 0; j < words; ++j)
            linStep(b.A[j], b.lin[j]);
    else
        for (int j = 0; j < words; ++j)
            expStep(b.A[j], b.expc[j]);
}

void ToneChannel::hitBank(int32_t v, ToneRandom& rnd, int ch)
{
    const auto& TT = ToneTables::get();
    Bank& b = bk;
    const bool h1 = model_ == ToneModel::H1;
    const BankWave& w = bankWave(s_.code);
    const int N = w.n;

    // strike amplitudes (section 4)
    const int32_t tb = s_.timbre >= 50 ? 32767 : int32_t(std::nearbyint(655.36 * s_.timbre));
    const int K = qmul(tb, N - 1);
    const int32_t J = h1 ? 0 : s16(32767 - asr(32767, b.n));
    int32_t S[16] {};
    S[0] = w.b[0];
    auto factor = [&](int k) {
        const int32_t r = rnd.next(ch);
        const int32_t q = qmul(k == 1 ? J >> 1 : J, r);
        return s16((q >> 1) + 16384);
    };
    int k = 1;
    for (; k <= K && k < N; ++k)
        S[k] = rsh(P(factor(k), w.b[k]), -1);
    const int32_t tv = qmul(v, lin(s_.timbEnv));
    PFloat run { -1, 16384 };
    if (tv > 8191)
    {
        const int32_t x = rsh(P(s16(tv - 8192), 10923), -2);
        const PFloat rho = TT.roll[size_t(qmul(x, 127))];
        for (; k < N; ++k)
        {
            const int32_t f = factor(k);
            run = pfMul(rho, run);
            S[k] = rsh(P(f, pfApply(run, w.b[k])), -1);
        }
    }
    else
    {
        const PFloat rho = TT.roll[0];
        const PFloat X { 0, qsq(s16(4 * tv)) };
        for (; k < N; ++k)
        {
            const int32_t f = factor(k);
            run = pfMul(rho, run);
            S[k] = rsh(P(f, pfApply(pfMul(run, X), w.b[k])), -1);
        }
    }
    for (int i = 0; i < 16; ++i)
        b.S[i] = S[i];

    decLoWeights(v);

    // partial 0: sine-voice strike; partials 1..15: merge with what still rings (section 7)
    const int32_t p = pamt();
    const int32_t h = v >> 1;
    const int n = b.n;
    const int32_t cap = rsh(sat40(P(32767, S[0]) + P(p, 32767) + P(p, 32767)), 2);
    int32_t n0 = b.n;
    strike(v, p, P(S[0], h), b.P, b.A[0], n0, b.ph[0], cap);
    b.g[0] = b.P.hi();
    b.g[1] = b.A[0].hi();
    const int last = h1 ? 2 : 16;
    for (int i = 1; i < last; ++i)
    {
        const int32_t Nk = rs(P(S[i], h));
        const int32_t O = lsr(b.A[i].hi(), n);
        const int32_t A = merge(Nk, O, b.ph[i], 32767, i >= 2);
        b.A[i].setHi(A);
        b.g[i + 1] = A;
    }
    b.n = 0;
    recomputeBank(kDecay);
}
} // namespace syd
