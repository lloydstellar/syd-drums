// Cymbal waves C1, C2: six squares, lowpass, resonator, highpass (docs/spec/tone-cymbal.md).
#include "Tables.h"
#include "Tone.h"
#include "ToneMath.h"

namespace syd
{
using namespace fx;
using namespace tm;

void ToneChannel::recomputeCymbal(int what)
{
    if (!(what & kDecay))
        return;
    const auto& T = Tables::get();
    Cymbal& c = cy;
    const int d = s_.decay;
    c.rate = store32(sat40(mul32(uint32_t(T.linSlope[size_t(d)]), qmul(wHi_, c.Ai)) + mul32(loRate(), qmul(wLo_, c.Ai))));
    c.kexp = interp(T.expCoef, rsh(sat40(P(wHi_, T.expIndex[size_t(d)]) + P(wLo_, loTime())), 1));
}

Acc ToneChannel::processCymbal()
{
    const auto& TT = ToneTables::get();
    Cymbal& c = cy;
    const int32_t A = c.A.hi();
    Acc acc = 0;
    for (int k = 0; k < 6; ++k)
    {
        c.ph[k] = u16(c.ph[k] + inc_[size_t(k)]);
        acc = sat40(acc + P(A, 4096));
        if (c.ph[k] & 0x8000)
            acc = sat40(acc - P(A, 8192));
    }
    int32_t x = rs(acc);
    for (auto& y : c.lp)
    {
        y = rs(sat40(P(y, c.a) + P(x, c.b)));
        x = y;
    }
    // resonator (section 4)
    const int32_t c2 = TT.resC2[size_t(s_.spectra)], c3 = TT.resC3[size_t(s_.spectra)];
    const int32_t qo = c.q, ro = c.r, vo = c.v;
    c.p = rs(sat40(sat40(W(c.p) + P(c2, vo)) + P(c2, vo)));
    Acc b = P(6144, x);
    c.q = rs(b);
    b = sat40(b + W(qo));
    c.r = rs(b);
    b = sat40(b + W(ro));
    b = sat40(sat40(b - P(c3, vo)) - P(c3, vo));
    b = sat40(b - W(c.p));
    c.t = rs(b);
    Acc a = sat40(sat40(W(vo) + P(c2, c.t)) + P(c2, c.t));
    c.v = rs(a);
    // highpass, two stages
    const int32_t tp = c.tp;
    c.tp = c.t;
    const int32_t zo = c.z;
    b = sat40(sat40(P(tp, -21892) - P(zo, -11015)) + P(c.t, 21892));
    c.z = rs(b);
    b = sat40(sat40(-P(c.w, -11015) + P(c.z, 21892)) + P(zo, -21892));
    c.w = rs(b);
    return shr(mulA(shc(b, c.n), G_), -3);
}

void ToneChannel::tickCymbalF4()
{
    const auto& T = Tables::get();
    Cymbal& c = cy;
    expStep(c.e, T.expCoef[size_t(rs(P(T.expIndex[size_t(s_.timbDec)], 1024)))]);
    const int32_t u = s16(qmul(15918, lin(s_.timbre)) + 16850);
    const int32_t base = qsq(u);
    const int32_t te = qmul(lin2(s_.timbEnv), 24103);
    const int32_t g = rs(sat40(W(base) + P(c.e.hi(), te)));
    c.b = g;
    c.a = s16(32767 - g);
    if (s_.decayType != 0)
        linStep(c.A, c.rate);
    else
        expStep(c.A, c.kexp);
}

void ToneChannel::hitCymbal(int32_t v)
{
    Cymbal& c = cy;
    decLoWeights(v);
    const int32_t e = c.e.hi();
    c.e.setHi(v >= e ? v : rs(sat40(W(e) + (W(v) >> 2))));
    const int32_t cur = lsr(c.A.hi(), c.n);
    c.A.setHi(v >= s16(cur) ? v : rs(sat40(W(s16(cur)) + (W(v) >> 2))));
    c.Ai = c.A.hi();
    const int n = c.n;
    for (auto& s : c.lp)
        s = asr(s, n);
    for (int32_t* s : { &c.tp, &c.z, &c.w, &c.p, &c.q, &c.r, &c.v })
        *s = asr(*s, n);
    c.n = 0;
    recomputeCymbal(kDecay);
}
} // namespace syd
