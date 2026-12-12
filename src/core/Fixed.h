// Fixed-point helpers for the engine's word semantics (docs/spec/README.md, "Numbers and fixed
// point", and effects-and-output.md section 0).
//
// The engine works on 16-bit words and 40-bit saturating accumulators. An accumulator value is
// held in an int64_t with 1.0 = 2^31; every operation that the spec says saturates clamps to the
// 40-bit range. A 32-bit "word pair" (high word saturated, low word raw) is held in an int64_t
// too, already sign-extended from 32 bits.
#pragma once

#include <cstdint>

namespace syd::fx
{
using Acc = int64_t;

constexpr Acc kAccMax = (Acc(1) << 39) - 1;
constexpr Acc kAccMin = -(Acc(1) << 39);

// Clamp to the 40-bit accumulator range.
constexpr Acc sat40(Acc a) { return a > kAccMax ? kAccMax : (a < kAccMin ? kAccMin : a); }

// Clamp to a signed 16-bit word.
constexpr int32_t sat16(int64_t x) { return x > 32767 ? 32767 : (x < -32768 ? -32768 : int32_t(x)); }

// Arithmetic shift right by s (s < 0 shifts left), saturating at 40 bits.
constexpr Acc shr(Acc a, int s)
{
    if (s >= 0)
        return a >> (s > 63 ? 63 : s);
    // a left shift of a 40-bit value by up to 16 bits still fits in 64 bits
    return sat40(a * (Acc(1) << (-s)));
}

// Convergent rounding of an accumulator to a 16-bit position: A / 2^16 rounded to the nearest
// integer, ties to even. The result is not yet clamped.
constexpr int64_t rnd(Acc a)
{
    const int64_t q = a >> 16; // floor
    const int64_t r = a & 0xFFFF;
    if (r > 0x8000 || (r == 0x8000 && (q & 1)))
        return q + 1;
    return q;
}

// Store to a 16-bit word with rounding (rs) or truncation (ts), saturating.
constexpr int32_t rs(Acc a) { return sat16(rnd(a)); }
constexpr int32_t ts(Acc a) { return sat16(a >> 16); }

// Fractional product of two 16-bit words as an accumulator value: 2ab.
constexpr Acc P(int32_t a, int32_t b) { return Acc(2) * a * b; }

// The usual Q15 product and square.
constexpr int32_t qmul(int32_t a, int32_t b) { return rs(P(a, b)); }
constexpr int32_t qsq(int32_t a) { return qmul(a, a); }

// The high and low halves of a 32-bit word pair or accumulator: the high half saturated and
// signed, the low half raw and unsigned.
constexpr int32_t hi(Acc x) { return sat16(x >> 16); }
constexpr int32_t lo(Acc x) { return int32_t(x & 0xFFFF); }

// W(acc): the 32-bit word pair taken from an accumulator, returned sign-extended.
// Above full scale it is "full scale plus the raw low bits".
constexpr Acc W(Acc a) { return Acc(hi(a)) * 65536 + lo(a); }

// The 32 x 16 multiply used by the channel tail, the EQ and the output sum:
//   dmul(c, X) = floor(c * lo(X) / 2^15) + 2 * c * hi(X)
// c is a 16-bit coefficient passed as a plain integer: 0..65535 for the coefficients the spec
// reads as unsigned, -32768..32767 for the signed ones. The result is about c * X / 32768.
constexpr Acc dmul(int32_t c, Acc x)
{
    const Acc low = (Acc(c) * lo(x) * 2) >> 16; // arithmetic shift = floor
    return sat40(low + Acc(2) * c * hi(x));
}

// Saturating accumulator sum.
constexpr Acc add(Acc a, Acc b) { return sat40(a + b); }

// The usual "lin" ramps of the control side: n * step, with the top value mapped to 32767.
constexpr int32_t lin(int32_t n, int32_t top, int32_t step) { return n == top ? 32767 : n * step; }
} // namespace syd::fx
