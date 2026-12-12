#include "Tail.h"

#include "Tables.h"

namespace syd
{
using namespace fx;

int32_t mix::toneGain(int m)
{
    if (m > 20)
        return 32767;
    return qsq(lin(m, 20, 1638)); // Mix 20 gives 32766
}

int32_t mix::noiseWord(int m, FilterType type)
{
    int32_t n = m <= 20 ? 32767 : 1638 * (40 - m);
    if (type == FilterType::LP12 || type == FilterType::BP6 || type == FilterType::HP12)
        n = qsq(n);
    return (2 * n) & 0xFFFF;
}

// ---------------------------------------------------------------------------------------------
// Distortion

void Distortion::set(int amount, DistType type)
{
    amount_ = amount;
    type_ = type;
    if (amount == 0)
        return; // bypass: the type's words are not rewritten
    const Tables& t = Tables::get();
    switch (type)
    {
    case DistType::Drive:
        drive_ = t.drive[size_t(amount)];
        makeup_ = t.makeup[size_t(amount)];
        break;
    case DistType::SampleHold:
        holdRate_ = t.holdRate[size_t(amount)];
        break;
    case DistType::Ring:
        ringInc_ = t.ringInc[size_t(amount)];
        break;
    }
}

// Interpolated table waveshaper (3.1).
Acc Distortion::shaper(Acc x) const
{
    const auto& T = Tables::get().shaper;
    const Acc v = dmul(drive_, x);
    const int32_t i = sat16((v * 16) >> 16);     // high half of v * 16, saturated
    const int k = 128 + (i >> 8);                 // segment 0..255
    const int64_t fr = (v >> 4) & 0xFFFF;         // fraction from the unsaturated value
    const int64_t y0 = T[size_t(k)];
    const int64_t y = y0 * 65536 + (T[size_t(k) + 1] - y0) * fr; // exact 16.16
    return dmul(makeup_, y);
}

Acc Distortion::process(Acc x)
{
    if (amount_ == 0)
        return x;
    switch (type_)
    {
    case DistType::Drive:
        return shaper(x);

    case DistType::SampleHold:
    {
        // Sample on the frame where the 16-bit phase add overflows from below 32768 to 32768 or
        // above; hold the high word on every other frame.
        const bool sample = holdPhase_ < 32768 && uint16_t(holdPhase_ + holdRate_) >= 32768;
        holdPhase_ = uint16_t(holdPhase_ + holdRate_);
        if (sample)
        {
            held_ = hi(x);
            return x;
        }
        return Acc(held_) * 65536;
    }

    case DistType::Ring:
    {
        const int32_t s = Tables::get().sine[ringPhase_ >> 5]; // phase before the increment
        ringPhase_ = uint16_t(ringPhase_ + ringInc_);
        return add(shr(x, 1), dmul(s, x));
    }
    }
    return x;
}

// ---------------------------------------------------------------------------------------------
// EQ

void ChannelEq::set(int freq, int gain)
{
    const Tables& t = Tables::get();
    const bool narrow = gain >= 18; // Q = 2 for -6..+24 dB, Q = 0.5 for the deeper cuts
    a_ = narrow ? t.eqAhi[size_t(freq)] : t.eqAlo[size_t(freq)];
    b_ = narrow ? t.eqBhi[size_t(freq)] : t.eqBlo[size_t(freq)];
    d_ = t.eqD[size_t(gain)];
    c_ = sat16(rnd(2 * P(t.eqK[size_t(gain)], b_)));
}

Acc ChannelEq::process(Acc x)
{
    const Acc s1n = add(s1_, shr(dmul(a_, s2_), -1));
    const Acc u = add(s1n, shr(dmul(b_, s2_), -1));
    const Acc e = sat40(x - u);
    const Acc s2n = add(s2_, shr(dmul(a_, e), -1));
    const Acc y = add(dmul(d_, x), dmul(c_, add(s2_, s2n)));
    s1_ = W(s1n);
    s2_ = W(s2n);
    return W(y);
}
} // namespace syd
