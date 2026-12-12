#include "Click.h"

#include "Fixed.h"
#include "Params.h"
#include "Tables.h"

#include <cmath>

namespace syd
{
using namespace fx;

namespace
{
struct TypeSettings
{
    int32_t TL, N0, N1, a1, KD, N, base, d1, d2, KS;
};

// The 36 types of click.md section 7, built from the rules and design values given there.
struct TypeTable
{
    TypeSettings t[36] {};

    TypeTable()
    {
        // n1..n9 (gate A)
        const int32_t tl[9] = { 32767, 27648, 26624, 25600, 24576, 26624, 28672, 30720, 32767 };
        const int32_t kd[9] = { 32448, 32384, 32320, 32224, 32128, 32224, 32320, 32384, 32448 };
        const int32_t a1[9] = { 0, 0, 0, 0, 30472, 27302, 22607, 8053, -4016 };
        const double lpHz[3] = { 1100, 2200, 3300 };
        for (int i = 0; i < 9; ++i)
        {
            TypeSettings s {};
            s.TL = tl[i];
            s.KD = kd[i];
            if (i < 3)
            {
                s.a1 = int32_t(std::nearbyint(32768 * std::exp(-2 * 3.141592653589793 * lpHz[i] / kFs)));
                s.N1 = 32768 - s.a1;
                s.N0 = 0;
            }
            else if (i == 3)
                s.N0 = 32767;
            else
            {
                s.a1 = a1[i];
                const int32_t b = (32769 + s.a1) >> 1;
                s.N0 = b;
                s.N1 = -b;
            }
            t[i] = s;
        }
        // P1..P9 and PH1..PH9 (gate B)
        const int32_t pulseN[9] = { 19, 15, 13, 11, 9, 7, 5, 3, 1 };
        const int32_t pha1[9] = { 29922, 29650, 29381, 29114, 28849, 28586, 28326, 28067, 27810 };
        for (int i = 0; i < 9; ++i)
        {
            TypeSettings p {};
            p.TL = 32767;
            p.N = pulseN[i];
            p.N0 = 32767;
            t[9 + i] = p;
            TypeSettings h = p;
            h.a1 = pha1[i];
            const int32_t b = i == 7 ? 30417 : (32769 + h.a1) >> 1;
            h.N0 = b;
            h.N1 = -b;
            t[18 + i] = h;
        }
        // C1..C9 (gate C): design values for the odd types, midpoints rounded up for the even ones
        int32_t d1[9] = { 1377, 0, 2856, 0, 5610, 0, 10737, 0, 20305 };
        int32_t d2[9] = { 3441, 0, 4543, 0, 5661, 0, 6332, 0, 5162 };
        for (int i = 1; i < 9; i += 2)
        {
            d1[i] = (d1[i - 1] + d1[i + 1] + 1) >> 1;
            d2[i] = (d2[i - 1] + d2[i + 1] + 1) >> 1;
        }
        for (int i = 0; i < 9; ++i)
        {
            TypeSettings c {};
            c.TL = 16384;
            c.N0 = 32767;
            c.KD = 32640 - 16 * i;
            c.KS = 29696 - 512 * i;
            c.base = 344;
            c.d1 = d1[i];
            c.d2 = d2[i];
            t[27 + i] = c;
        }
    }
};

const TypeTable& types()
{
    static const TypeTable t;
    return t;
}
} // namespace

void Click::set(int type, int level)
{
    type_ = type;
    level_ = level;
    const TypeSettings& s = types().t[type];
    gA_ = type <= 8 ? 32767 : 0;
    gB_ = type >= 9 && type <= 26 ? 32767 : 0;
    gC_ = type >= 27 ? 32767 : 0;
    KD_ = s.KD;
    N_ = s.N;
    base_ = s.base;
    d1_ = s.d1;
    d2_ = s.d2;
    KS_ = s.KS;
    const int32_t lvl = qmul(qsq(lin(level, 50, 655)), s.TL);
    b1_ = qmul(s.N1, lvl);
    b0_ = qmul(s.N0, lvl);
    a1_ = s.a1;
}

void Click::glideIncrements()
{
    const Acc a = add(Acc(base_) * 65536, P(env_, d1_));
    incA_ = rs(a);
    incB_ = rs(add(a, P(env_, d2_)));
}

void Click::trigger(int32_t v)
{
    const int32_t v2 = qsq(v);
    es_ = sat16(es_ + qmul(v2, gC_));
    en_ = sat16(en_ + qmul(v2, gA_));
    pulse_ = rs(P(v2, gB_) >> 1);
    cnt_ = N_;
    env_ = 32767;
    glideIncrements();
    phA_ = phB_ = 0;
    osc_ = 0;
}

int32_t Click::process(int32_t noise)
{
    Acc a = add(Acc(pulse_) * 65536, P(es_, osc_));
    const int32_t xNew = rs(add(a, P(en_, noise)));
    y_ = rs(add(add(P(b1_, x_), P(b0_, xNew)), P(a1_, y_)));
    x_ = xNew;
    return y_;
}

void Click::tickF2()
{
    if ((cnt_ & 1) == 0)
        pulse_ = 0;
    es_ = int32_t((int64_t(es_) * KD_) >> 15);
    en_ = int32_t((int64_t(en_) * KD_) >> 15);
    const auto& S = Tables::get().sine;
    osc_ = rs((Acc(S[size_t(phA_ >> 5)]) + S[size_t(phB_ >> 5)]) * 32768);
    phA_ = (phA_ + incA_) & 0xFFFF;
    phB_ = (phB_ + incB_) & 0xFFFF;
}

void Click::tickF4() { cnt_ = cnt_ - 2 < 0 ? 0 : cnt_ - 2; }

void Click::tickF16()
{
    env_ = int32_t((int64_t(env_) * KS_) >> 15);
    glideIncrements();
}
} // namespace syd
