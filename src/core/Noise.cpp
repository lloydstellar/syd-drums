#include "Noise.h"

#include "Tables.h"

#include <algorithm>

namespace syd
{
using namespace fx;

namespace
{
// A 32-bit word (two's complement) from an accumulator: high half saturated, low half raw.
int32_t word32(Acc a) { return int32_t(uint32_t(W(a))); }

// mul32(w, A) = floor(w * A / 2^15) as a 32-bit word (envelopes.md 5).
int32_t mul32(int32_t w, int32_t A) { return word32(dmul(w, A)); }

// 16-bit sum of two non-negative words; an overflow gives 32767 (envelopes.md 5, step 3).
int32_t addClip(int32_t a, int32_t b)
{
    const int32_t s = int16_t(uint16_t(a + b));
    return s < 0 ? 32767 : s;
}

// Rescale a filter state word by 2^-sh with rounding (renormalisation down) or by 2 (up).
int32_t scaleDown(int32_t s, int sh) { return rs(shr(Acc(s) * 65536, sh)); }
int32_t scaleUp(int32_t s) { return sat16(Acc(s) * 2); }

constexpr int32_t kClapTail[9] = { 198, 119, 81, 59, 44, 34, 26, 20, 16 };

struct TypeWords
{
    int32_t z1, z2, scale, offset, lo, hi;
};

// noise.md 4.3, 5.3 and 5.4, in FilterType order.
constexpr TypeWords kTypeWords[7] = {
    { -32768, -32768, 32767, 0, 1812, 5600 },   // LP12
    { -32768, -32768, 32113, 655, 2560, 6656 }, // LP24
    { 0, -32768, 32767, 0, 21539, 13312 },      // BP6
    { 0, -32768, 32767, 0, 21539, 13312 },      // BP12
    { 0, 0, 32113, 0, 7215, 21048 },            // HP12
    { 0, 0, 31457, 0, 10240, 26624 },           // HP24
    { -32768, -32768, 32767, 0, 2560, 6656 },   // HPHC
};
} // namespace

// ------------------------------------------------------------------------------------ source

NoiseSource::NoiseSource()
{
    for (int c = 0; c < kNumChannels; ++c)
        own_[size_t(c)] = uint32_t(c + 1) * 2654435769u;
}

void NoiseSource::step()
{
    shared_ = next(shared_);
    for (auto& s : own_)
        s = next(s);
}

int32_t NoiseSource::word(int ch, bool independent) const
{
    if (independent)
        return int16_t(own_[size_t(ch)] >> 16);
    const uint16_t hi = uint16_t(shared_ >> 16), lo = uint16_t(shared_);
    return int16_t((ch & 1) ? uint16_t(hi ^ lo) : hi);
}

// ----------------------------------------------------------------------------------- channel

NoiseChannel::NoiseChannel()
{
    setFilterType(FilterType::LP12);
    setFilterFreq(25);
    setFilterRes(0);
    setFilterEnv(50);
    rebuildBlock();
}

void NoiseChannel::setFilterType(FilterType t)
{
    type_ = t;
    const auto& w = kTypeWords[int(t)];
    z1_ = w.z1;
    z2_ = w.z2;
    scale_ = w.scale;
    offset_ = w.offset;
    updateQw();
}

void NoiseChannel::setFilterFreq(int f)
{
    freq_ = f;
    base_ = lin(f, 50, 655);
}

void NoiseChannel::setFilterRes(int r)
{
    res_ = r;
    g20_ = r == 0 ? 32767 : 1638 * (20 - r);
    R_ = qmul(g20_, 29184) + 3584;
    updateQw();
}

void NoiseChannel::updateQw()
{
    const auto& w = kTypeWords[int(type_)];
    Qw_ = w.lo + qmul(32767 - qsq(32767 - g20_), w.hi - w.lo);
}

void NoiseChannel::setFilterEnv(int e) { amt_ = e == 0 ? -32767 : e == 100 ? 32767 : 655 * (e - 50); }

void NoiseChannel::setNoiseWord(int32_t n2) { N_ = n2; }

// ------------------------------------------------------------------------- envelope settings

void NoiseChannel::rebuildBlock()
{
    const Tables& T = Tables::get();
    const auto d = size_t(set_.decay), l = size_t(decLoIndex_), a = size_t(set_.attack);
    const auto type = EnvDecayType(set_.decayType);
    Block b;
    if (set_.mode == 0)
    {
        b.S = -T.attackSlope[a];
        if (type == EnvDecayType::Exp)
        {
            b.XD = T.expIndex[d];
            b.XL = T.expIndex[l];
        }
        else if (type == EnvDecayType::Lin)
        {
            b.LD = T.linSlope[d] >> 1;
            b.LL = T.linSlope[l] >> 1;
        }
        else
        {
            b.HD = T.gateHold[d];
            b.HL = T.gateHold[l];
        }
    }
    else
    {
        const int32_t r = T.rateSlope[a], pd = T.ratePeriod[a], td = T.decayLen[d], tl = T.decayLen[l];
        const bool clap = set_.mode >= 4;
        switch (set_.mode)
        {
        case 1: b.S = -(1 << 29); b.LD = b.LL = r; b.Ct = r; break;
        case 2: b.S = -r; b.LD = b.LL = 1 << 26; b.Ct = 1 << 26; break;
        case 3: b.S = -2 * r; b.LD = b.LL = 2 * r; b.Ct = 2 * r; break;
        default: b.S = -(1 << 29); b.LD = b.LL = r; b.Kt = kClapTail[set_.mode - 4]; break;
        }
        auto cycles = [&](int32_t t) { return clap ? t / pd : 32767; };
        if (type == EnvDecayType::Exp)
        {
            b.YD = cycles(td);
            b.YL = cycles(tl);
            b.QD = std::max(1, (clap ? 3 * td : td) / pd);
            b.QL = std::max(1, (clap ? 3 * tl : tl) / pd);
        }
        else if (type == EnvDecayType::Lin)
        {
            b.YD = cycles(td);
            b.YL = cycles(tl);
            b.BD = std::min(32767, 32767 * pd / td);
            b.BL = std::min(32767, 32767 * pd / tl);
            if (clap)
            {
                b.BD /= 2;
                b.BL /= 2;
            }
        }
        else
        {
            b.YD = td / pd;
            b.YL = tl / pd;
        }
    }
    blk_ = b;
}

// Per-note values from the block and the weights (envelopes.md 5, step 5).
void NoiseChannel::computePerNote()
{
    auto xf16 = [&](int32_t a, int32_t b) { return rs(add(P(wD_, a), P(wL_, b))); };
    auto xf32 = [&](int32_t a, int32_t b) { return word32(add(dmul(wD_, a), dmul(wL_, b))); };
    note_.lin = xf32(blk_.LD, blk_.LL);
    note_.hold = xf16(blk_.HD, blk_.HL);
    note_.kd = blk_.XD == 0 ? 0 : Tables::get().expCoef[size_t(uint16_t(xf16(blk_.XD, blk_.XL)) >> 5)];
    note_.bstep = xf16(blk_.BD, blk_.BL);
    note_.ncyc = xf16(blk_.YD, blk_.YL);
    note_.pfac = blk_.QD == 0 ? 32768 : envPeakFactor(xf16(blk_.QD, blk_.QL)) + 1;
}

void NoiseChannel::setEnvSettings(const NoiseEnvSettings& s, bool liveEdit)
{
    set_ = s;
    if (s.decLo > 0)
        decLoIndex_ = s.decLo - 1;
    rebuildBlock();
    if (!liveEdit)
        return;
    // envelopes.md 11: the original's behaviour on a sounding note.
    computePerNote();
    if (set_.mode == 0)
    {
        if (thr_ != 0)
            c_ = blk_.S;
        else
        {
            if (gate_ >= 0)
                gate_ = note_.hold;
            k_ = note_.kd;
            c_ = word32(shr(dmul(target_, note_.lin), -sh_));
        }
    }
    else if (note_.ncyc >= 0)
        cycles_ = note_.ncyc;
}

// ------------------------------------------------------------------------------------ events

void NoiseChannel::trigger(int32_t v, bool echo)
{
    if (echo && thr_ != 0)
        return;
    renormDown();
    peak_ = v > peak_ ? v : addClip(peak_, v >> 2);
    const int32_t m = mantissa();
    if (thr_ == 0)
        target_ = v > m ? v : addClip(m, v >> 2);
    else
        target_ = v;
    thr_ = target_;

    if (set_.decLo == 0)
    {
        wD_ = 32767;
        wL_ = 0;
    }
    else
    {
        // the weights follow the attack target, which equals v except on a soft re-hit
        int32_t t = std::max(0, target_ - 8192);
        t = rs(2 * P(t, 21845));
        wD_ = qsq(t);
        wL_ = 32767 - wD_;
    }
    computePerNote();

    int32_t w = int16_t(uint16_t(target_ - m));
    if (w == 0)
        w = 1;
    c_ = mul32(w, blk_.S);
    k_ = 0;
    cycles_ = note_.ncyc;
    gate_ = -1;
}

void NoiseChannel::choke()
{
    c_ = 1 << 23;
    k_ = 1024;
    gate_ = 0;
    thr_ = 0;
    note_.ncyc = 0;
    note_.pfac = 0;
    note_.bstep = 32767;
    for (FilterSection* s : { &s1_, &s2_ })
        s->lp = s->d1 = s->d2 = s->bp = 0;
}

// --------------------------------------------------------------------------------- per frame

void NoiseChannel::step(FilterSection& s, int32_t x)
{
    const Acc gx = P(G_, x);
    const int32_t lp = rs(add(add(Acc(s.lp) * 65536, P(kf_, s.bp)), P(kf_, s.bp)));
    const int32_t d1 = rs(gx);
    const int32_t d2 = rs(add(gx, -P(z1_, s.d1)));
    Acc h = add(gx, -P(z1_, s.d1));
    h = add(h, -P(z2_, s.d2));
    h = add(h, -P(kq_, s.bp));
    h = add(h, -P(kq_, s.bp));
    h = add(h, -Acc(lp) * 65536);
    const int32_t hp = rs(h);
    const int32_t bp = rs(add(add(Acc(s.bp) * 65536, P(kf_, hp)), P(kf_, hp)));
    s = { lp, d1, d2, hp, bp };
}

int32_t NoiseChannel::process(int32_t noiseWord)
{
    vca_ = qmul(mantissa(), noiseWord);
    step(s1_, vca_);
    int32_t x2 = 0;
    switch (type_)
    {
    case FilterType::LP24: x2 = s1_.lp; break;
    case FilterType::BP12: x2 = s1_.bp; break;
    case FilterType::HP24:
    case FilterType::HPHC: x2 = s1_.hp; break;
    default: break; // one-section types: section 2 runs on 0 (noise.md 4.3)
    }
    step(s2_, x2);
    switch (type_)
    {
    case FilterType::LP12: tap_ = s1_.lp; break;
    case FilterType::LP24: tap_ = s2_.lp; break;
    case FilterType::BP6: tap_ = s1_.bp; break;
    case FilterType::BP12: tap_ = s2_.bp; break;
    case FilterType::HP12: tap_ = s1_.hp; break;
    default: tap_ = s2_.hp; break;
    }
    return tap_;
}

// ------------------------------------------------------------------------------- task groups

void NoiseChannel::tick()
{
    const uint32_t dV = uint32_t(k_) * uint16_t(mantissa()) + uint32_t(c_);
    V_ -= dV;
    const int32_t m = mantissa();
    const int32_t w = sh_ >= 16 ? (m < 0 ? -1 : 0) : (m >> sh_);
    const bool end = int32_t(dV) >= 0 ? thr_ > w : uint16_t(w) > uint16_t(thr_);
    if (end)
        segmentEnd();
}

void NoiseChannel::segmentEnd()
{
    const int32_t w0 = thr_;
    V_ = (uint32_t(uint16_t(thr_)) << 16) | (V_ & 0xFFFF);
    updateCoefs();
    thr_ = 0;
    k_ = note_.kd;
    c_ = mul32(w0, note_.lin);
    if (w0 != 0)
    {
        gate_ = note_.hold;
        if (set_.mode != 0 && cycles_ <= 0)
        {
            k_ = blk_.Kt;
            c_ = blk_.Ct;
        }
        return;
    }
    gate_ = -1;
    if (cycles_ == 0)
        return;
    renormDown();
    const Acc a = add(Acc(2) * note_.pfac * peak_, -Acc(2) * note_.bstep * target_);
    const int32_t p = a < 0 ? 0 : ts(a);
    if (p == 0)
        cycles_ = 0;
    thr_ = p;
    peak_ = p;
    c_ = mul32(p, blk_.S);
    k_ = 0;
    cycles_ = int16_t(uint16_t(cycles_ - 1));
    if (cycles_ == 0)
        peak_ = 0;
}

void NoiseChannel::gateAndUpdate()
{
    if (gate_ > 0)
        --gate_;
    else if (gate_ == 0)
    {
        k_ = 4096;
        c_ = int32_t(uint32_t(c_) & 0xFFFF0000u);
        gate_ = -1;
    }
    updateCoefs();
}

void NoiseChannel::renormDown()
{
    const int sh = sh_;
    c_ = word32(Acc(c_) >> sh);
    const int32_t m = scaleDown(mantissa(), sh);
    V_ = (uint32_t(uint16_t(m)) << 16) | (V_ & 0xFFFF);
    for (FilterSection* s : { &s1_, &s2_ })
    {
        s->lp = scaleDown(s->lp, sh);
        s->d1 = scaleDown(s->d1, sh);
        s->d2 = scaleDown(s->d2, sh);
        s->bp = scaleDown(s->bp, sh);
    }
    sh_ = 0;
}

void NoiseChannel::renormUp()
{
    const int32_t m = mantissa();
    if (thr_ != 0 || m >= 16384 || sh_ >= 16)
        return;
    ++sh_;
    c_ = word32(Acc(c_) * 2);
    V_ = (uint32_t(uint16_t(m << 1)) << 16) | (V_ & 0xFFFF);
    for (FilterSection* s : { &s1_, &s2_ })
    {
        s->lp = scaleUp(s->lp);
        s->d1 = scaleUp(s->d1);
        s->d2 = scaleUp(s->d2);
        s->bp = scaleUp(s->bp);
    }
}

// Coefficient update (noise.md 5.3 to 5.5).
void NoiseChannel::updateCoefs()
{
    const Tables& T = Tables::get();
    const int32_t s = rs(add(Acc(base_) * 65536, shr(P(amt_, mantissa()), sh_)));
    int32_t cw = int16_t(uint16_t(qmul(s, scale_) + offset_));
    if (cw < 0)
        cw = 0;
    const int i = cw >> 6;

    int32_t gt = Qw_;
    switch (type_)
    {
    case FilterType::BP6:
    case FilterType::BP12: gt = rs(2 * P(kq_, Qw_)); break; // kq_ still holds the previous update's word
    case FilterType::HP12:
    case FilterType::HP24:
    {
        const int32_t c2 = qmul(cw, cw), c3 = qmul(cw, c2);
        const int32_t p = int16_t(uint16_t((c3 >> 1) + (cw >> 2) + (c2 >> 2)));
        gt = qmul(32767 - qmul(p, 32000), Qw_);
        break;
    }
    case FilterType::HPHC:
    {
        const int32_t h = rs(add(Acc(R_) * 65536, -P(R_, R_)));
        gt = qmul(32767 - qmul(cw, h), Qw_);
        break;
    }
    default: break;
    }
    G_ = int32_t((uint32_t(uint16_t(gt)) * uint32_t(uint16_t(N_))) >> 16);

    const int32_t gm = T.poleMant[size_t(i)], ge = T.poleExp[size_t(i)];
    const Acc a = add(shr(shr(P(gm, gm), ge), ge), shr(shr(P(gm, R_), ge), -1));
    const int32_t y = ts(shr(a, 6));
    const int j = y >> 6;
    const int32_t fr = (y << 10) & 0xFFFF;
    const int32_t i0 = T.invSqrt[size_t(j)], i1 = T.invSqrt[size_t(j + 1)];
    const int32_t w = i0 + int32_t((int64_t(i1 - i0) * fr) >> 16);
    kf_ = rs(shr(P(gm, w), ge));
    kq_ = rs(P(R_, w));
}
} // namespace syd
