// Integer helpers shared by the tone models (docs/spec/tone-common.md 1.1). Internal to the core.
#pragma once

#include "Fixed.h"
#include "Tone.h"
#include "ToneTables.h"

#include <cstdint>

namespace syd::tm
{
using fx::Acc;
using Env32 = ToneChannel::Env32;

// A 32-bit (hi:lo) value as an accumulator, hi read signed.
inline Acc acc32(uint32_t v) { return Acc(int32_t(v)); }

// The word x in the upper half of an accumulator.
inline Acc W(int32_t x) { return Acc(x) * 65536; }

// store32(A) = (ts(A) : lo(A)).
inline uint32_t store32(Acc a) { return (uint32_t(uint16_t(fx::ts(a))) << 16) | uint32_t(a & 0xFFFF); }

// mul32x16 of a 32-bit value or an accumulator by a word g >= 0.
inline Acc mul32(uint32_t r, int32_t g) { return fx::dmul(g, acc32(r)); }
inline Acc mulA(Acc a, int32_t g) { return fx::dmul(g, a); }

// Doubling of a 32-bit decrement as a 40-bit shift with the upper word saturating.
inline uint32_t dbl32(uint32_t r) { return store32(fx::shr(acc32(r), -1)); }

// rs(A, s) = rs(A >> s), s < 0 shifts left (saturating).
inline int32_t rsh(Acc a, int s) { return fx::rs(fx::shr(a, s)); }

// Shift by a block exponent or stored shift word, clamped to -16..16.
inline Acc shc(Acc a, int32_t s) { return fx::shr(a, s < -16 ? -16 : (s > 16 ? 16 : s)); }

// 16-bit wrap-around of an integer, read signed or unsigned.
inline int32_t s16(int32_t x) { return int16_t(uint16_t(x)); }
inline uint16_t u16(int32_t x) { return uint16_t(x); }

// Register shifts of a word by a count 0..16 (16 clears the word, sign fill for asr).
inline int32_t lsr(int32_t w, int n) { return n >= 16 ? 0 : int32_t(uint16_t(w) >> n); }
inline int32_t asr(int32_t w, int n) { return n >= 16 ? (int16_t(w) < 0 ? -1 : 0) : int32_t(int16_t(w) >> n); }

// Envelope steps (tone-common.md 1.1).
inline void linStep(Env32& e, uint32_t r)
{
    uint32_t v = e.v - r;
    if (v & 0x80000000u)
        v &= 0xFFFFu;
    e.v = v;
}
inline void expStep(Env32& e, int32_t c) { e.v -= (e.v >> 16) * uint32_t(uint16_t(c)); }

// Redundant sign bits of a word (0..15).
inline int nsb(int32_t m)
{
    const int32_t v = s16(m);
    const int sign = (v >> 15) & 1;
    int n = 0;
    for (int b = 14; b >= 0 && ((v >> b) & 1) == sign; --b)
        ++n;
    return n;
}

inline PFloat pfMul(PFloat a, PFloat b)
{
    const int na = nsb(a.m), nb = nsb(b.m);
    Acc acc = fx::P(a.m, b.m);
    acc = fx::shr(acc, -na);
    acc = fx::shr(acc, -nb);
    return { s16(a.e + b.e + na + nb), fx::rs(acc) };
}

inline int32_t pfApply(PFloat p, int32_t x) { return fx::rs(shc(fx::P(p.m, s16(x)), p.e)); }

// Fractional division; any overflow gives 32767, b = 0 is replaced by 1.
inline int32_t divf(int32_t a, int32_t b)
{
    if (b == 0)
        b = 1;
    const int64_t n = int64_t(a) * 32768;
    int64_t q = (n < 0 ? -n : n) / (b < 0 ? -b : b);
    if ((n < 0) != (b < 0))
        q = -q;
    return q > 32767 || q < -32768 ? 32767 : int32_t(q);
}

// Interpolated read T<x> of a table with 1025 or 2049 entries.
template <typename T>
inline int32_t interp(const T& tab, int32_t x)
{
    const int i = uint16_t(x) >> 5, f = uint16_t(x) & 31;
    const int32_t a = tab[size_t(i)], b = tab[size_t(i + 1)];
    const int32_t d = s16(b - a);
    return s16(a + ((d * (f << 11)) >> 16));
}

// lin(x) and lin2(x) (tone-common.md 7).
inline int32_t lin(int32_t x) { return x >= 50 ? 32767 : 655 * x; }
inline int32_t lin2(int32_t x) { return fx::qsq(lin(x)); }

// Sine merge (tone-common.md 8.2): new amplitude N into a ringing sine of amplitude O and phase
// theta. Returns the merged amplitude and moves theta.
int32_t merge(int32_t N, int32_t O, uint16_t& theta, int32_t cap, bool full);

// Sine-voice strike (tone-common.md 8.1). P, D: punch and body (upper words written), n: block
// exponent (read, then set to 0), theta: oscillator phase. wt = the accumulator term Wt.
void strike(int32_t v, int32_t p, Acc wt, Env32& P, Env32& D, int32_t& n, uint16_t& theta, int32_t cap);
} // namespace syd::tm
