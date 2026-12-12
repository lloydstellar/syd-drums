// FM waves: the chain F1, F5, F6 and the stack F2, F3, F4, C3 (docs/spec/tone-fm.md).
#include "Tables.h"
#include "Tone.h"
#include "ToneMath.h"

namespace syd
{
using namespace fx;
using namespace tm;

namespace
{
struct ChainWords
{
    int32_t R1, R2, I1, I1e, I2, I2e;
};

ChainWords chainWords(const ToneSettings& s)
{
    static const int32_t kC[3][5] = { { 0, 32767, 0, 16384, 0 }, { 8192, 32767, 16384, 0, 32767 }, { 8192, 32767, 24576, 16384, 0 } };
    const int32_t* c = kC[s.code == 28 ? 0 : (s.code == 32 ? 1 : 2)];
    const int32_t ratio = ToneTables::get().fmRatio[size_t(s.spectra)];
    const int32_t tl = lin2(s.timbre), tel = lin2(s.timbEnv);
    ChainWords w;
    w.R1 = rsh(P(c[2], ratio), -1);
    w.R2 = s16(rsh(P(c[3], ratio), -1) + (c[4] >> 4));
    w.I1 = qmul(tl, c[0]);
    w.I1e = qmul(tel, c[0]);
    w.I2 = qmul(tl, c[1]);
    w.I2e = qmul(tel, c[1]);
    return w;
}

struct StackWords
{
    int32_t d2, d3, ratio, depth;
};

StackWords stackWords(const ToneSettings& s)
{
    const auto& TT = ToneTables::get();
    switch (s.code)
    {
    case 29: return { 16527, 16103, TT.fmRatio[size_t(s.spectra)], 0 };
    case 31: return { s16(8384 + 160 * s.spectra), s16(32384 - 320 * s.spectra), 1024, 8192 };
    default: return { 23527, 6103, TT.fmRatio[size_t(s.spectra)], 8192 }; // F3, C3
    }
}

inline int32_t fmTimbreCoef(int timbDec)
{
    const auto& T = Tables::get();
    return T.expCoef[size_t(rs(P(T.expIndex[size_t(timbDec)], 1024)) >> 1)];
}
} // namespace

void ToneChannel::recomputeFm(int what)
{
    if (!(what & kDecay))
        return;
    const auto& T = Tables::get();
    const int d = s_.decay;
    const uint32_t plin = uint32_t(ToneTables::get().punchRate[size_t(d)]) >> 1;
    const uint32_t linE = uint32_t(T.linSlope[size_t(d)]) >> 1, linL = loRate() >> 1;
    const int32_t kexp = interp(T.expCoef, rs(sat40(P(wHi_, T.expIndex[size_t(d)]) + P(wLo_, loTime()))));
    auto r2 = [&](int32_t a2i) { return store32(sat40(mul32(linE, qmul(wHi_, a2i)) + mul32(linL, qmul(wLo_, a2i)))); };
    if (model_ == ToneModel::FmChain)
    {
        fc.r1 = store32(mul32(plin, fc.A1i));
        fc.r2 = r2(fc.A2i);
        fc.kexp = kexp;
    }
    else
    {
        for (int k = 0; k < 3; ++k)
        {
            fs.r1[k] = store32(mul32(plin, fs.A1i[k]));
            fs.r2[k] = r2(fs.A2i[k]);
        }
        fs.kexp = kexp;
    }
}

Acc ToneChannel::processFmChain()
{
    const auto& S = Tables::get().sine;
    FmChain& f = fc;
    const ChainWords w = chainWords(s_);
    const int32_t inc0 = inc_[0];
    const int32_t e = f.e.hi();
    const uint16_t o1 = f.ph1;
    f.ph1 = u16(f.ph1 + rsh(P(inc0, w.R1), -5));
    Acc b = shr(P(inc0, w.R2), -5);
    const int32_t s1 = S[o1 >> 5];
    b = sat40(b + P(s1, w.I1));
    b = sat40(b + P(s1, qmul(e, w.I1e)));
    const uint16_t o2 = f.ph2;
    f.ph2 = u16(f.ph2 + rs(b));
    const int32_t s2 = S[o2 >> 5];
    b = P(s2, w.I2);
    b = sat40(b + P(s2, qmul(e, w.I2e)));
    b = shr(b, 5);
    const int32_t zo = f.z;
    b = sat40(b - P(zo, -32242));
    f.z = rs(b);
    b = sat40(P(zo, -32505) + P(f.z, 32505));
    b = shr(b, -5);
    b = sat40(b + W(inc0));
    const uint16_t o3 = f.ph3;
    f.ph3 = u16(f.ph3 + rs(b));
    const int32_t s3 = interp(S, o3);
    b = sat40(shr(P(s3, f.A1.hi()), -1) + P(s3, f.A2.hi()));
    b = shr(shc(b, f.n), 2);
    return shr(mulA(b, G_), -1);
}

Acc ToneChannel::processFmStack()
{
    const auto& S = Tables::get().sine;
    FmStack& f = fs;
    const StackWords w = stackWords(s_);
    const int32_t I = rs(sat40(W(lin2(s_.timbre)) + P(f.e.hi(), lin2(s_.timbEnv))));
    Acc acc = 0;
    int32_t base = inc_[0];
    for (int k = 0; k < 3; ++k)
    {
        if (k == 1)
            base = rsh(P(inc_[0], w.d2), -1);
        else if (k == 2)
            base = rsh(P(base, w.d3), -1);
        const uint16_t om = f.phm[k];
        f.phm[k] = u16(f.phm[k] + rsh(P(base, w.ratio), -5));
        const int32_t sm = S[om >> 5];
        const uint16_t oc = f.phc[k];
        f.phc[k] = u16(f.phc[k] + rs(sat40(P(sm, I) + W(base))));
        const int32_t s = interp(S, oc);
        if (k == 0)
            acc = sat40(shr(P(s, f.A1[0].hi()), -1) + P(s, f.A2[0].hi()));
        else
        {
            acc = sat40(acc + P(s, f.A1[k].hi()));
            acc = sat40(acc + P(s, f.A1[k].hi()));
            acc = sat40(acc + P(s, f.A2[k].hi()));
        }
    }
    acc = shr(shc(acc, f.n), 4);
    return shr(mulA(acc, qmul(G_, 10922)), -4);
}

void ToneChannel::tickFmF2()
{
    const int32_t ct = fmTimbreCoef(s_.timbDec);
    if (model_ == ToneModel::FmChain)
    {
        FmChain& f = fc;
        linStep(f.A1, f.r1);
        expStep(f.e, ct);
        if (s_.decayType != 0)
            linStep(f.A2, f.r2);
        else
            expStep(f.A2, f.kexp);
        return;
    }
    FmStack& f = fs;
    for (int k = 0; k < 3; ++k)
        linStep(f.A1[k], f.r1[k]);
    expStep(f.e, ct);
    for (int k = 0; k < 3; ++k)
    {
        if (s_.decayType != 0)
            linStep(f.A2[k], f.r2[k]);
        else
            expStep(f.A2[k], f.kexp);
    }
}

void ToneChannel::hitFm(int32_t v, ToneRandom& rnd, int ch)
{
    const int32_t p = pamt();
    const int32_t h = v >> 1;
    auto retrig = [&](Env32& e) {
        const int32_t old = e.hi();
        e.setHi(v >= old ? v : rs(sat40(W(old) + (W(v) >> 2))));
    };
    if (model_ == ToneModel::FmChain)
    {
        FmChain& f = fc;
        retrig(f.e);
        decLoWeights(v);
        const int32_t cap = rsh(sat40(W(32767) + P(p, 32767) + P(p, 32767)), 2);
        strike(v, p, W(h), f.A1, f.A2, f.n, f.ph3, cap);
        f.A1i = f.A1.hi();
        f.A2i = f.A2.hi();
        recomputeFm(kDecay);
        return;
    }
    FmStack& f = fs;
    const StackWords w = stackWords(s_);
    const int32_t J = s16(32767 - asr(32767, f.n));
    const int32_t jw = qmul(J, w.depth);
    f.wv[0] = s16((qmul(jw, rnd.next(ch)) >> 1) + 16384);
    f.wv[1] = s16((qmul(jw, rnd.next(ch)) >> 1) + 16384);
    f.wv[2] = 16384;
    retrig(f.e);
    decLoWeights(v);
    for (int k = 0; k < 3; ++k)
    {
        const int32_t cap = rsh(sat40(W(f.wv[k]) + 2 * W(p)), 2);
        int32_t n = f.n;
        strike(v, p, P(f.wv[k], h), f.A1[k], f.A2[k], n, f.phc[k], cap);
        f.A1i[k] = f.A1[k].hi();
        f.A2i[k] = f.A2[k].hi();
    }
    f.n = 0;
    recomputeFm(kDecay);
}
} // namespace syd
