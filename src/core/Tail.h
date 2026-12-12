// The channel tail (docs/spec/effects-and-output.md): mix law, tail sum, distortion, click
// insertion and the channel EQ. Each block is a small class that can be fed directly in tests.
#pragma once

#include "Fixed.h"
#include "Params.h"

#include <cstdint>

namespace syd
{
// Mix law (section 1). Both words are written when Mix changes and are not smoothed.
namespace mix
{
// Tone gain G: the tone model's last multiplication.
int32_t toneGain(int mix);
// Noise word N = 2n (unsigned 16-bit) for the noise filter input gain (noise.md 5.2): n is
// squared here for the one-section filter types LP12, BP6 and HP12.
int32_t noiseWord(int mix, FilterType type);
} // namespace mix

// Section 2: tone accumulator plus the noise tap word shifted down by the envelope exponent,
// divided by 4 without rounding.
inline fx::Acc tailSum(fx::Acc tone, int32_t noiseTap, int noiseShift)
{
    const fx::Acc noise = fx::shr(fx::Acc(noiseTap) * 65536, noiseShift);
    return fx::shr(fx::add(tone, noise), 2);
}

// Section 4: click word of the previous frame added after the distortion; the result is the
// 32-bit EQ input word X_c.
inline fx::Acc clickInsert(fx::Acc x, int32_t click) { return fx::W(fx::add(x, fx::Acc(click) * 65536)); }

// Section 3: driv, Srr and rinG. Amount 0 is a hard bypass for every type.
class Distortion
{
public:
    void set(int amount, DistType type);
    fx::Acc process(fx::Acc x);

    int amount() const { return amount_; }
    DistType type() const { return type_; }

    // Derived words, exposed for tests and the comparison tools.
    int32_t drive() const { return drive_; }
    int32_t makeup() const { return makeup_; }
    int32_t holdRate() const { return holdRate_; }
    int32_t ringInc() const { return ringInc_; }

private:
    fx::Acc shaper(fx::Acc x) const;

    int amount_ = 0;
    DistType type_ = DistType::Drive;
    int32_t drive_ = 0, makeup_ = 0, holdRate_ = 0, ringInc_ = 0;

    // State: never reset by notes or preset loads; each phase advances only while its own type
    // is active with an amount above 0.
    uint16_t holdPhase_ = 0;
    int32_t held_ = 0;
    uint16_t ringPhase_ = 0;
};

// Section 5: peaking EQ as "flat gain plus band-pass", state-variable structure with 32-bit states.
class ChannelEq
{
public:
    ChannelEq() { set(25, 24); }
    void set(int freq, int gain);
    // Input X_c (32-bit word), returns the output word Y_c.
    fx::Acc process(fx::Acc x);

    int32_t a() const { return a_; }
    int32_t b() const { return b_; }
    int32_t c() const { return c_; }
    int32_t d() const { return d_; }

private:
    int32_t a_ = 0, b_ = 0, c_ = 0, d_ = 0;
    fx::Acc s1_ = 0, s2_ = 0; // stored as W(.) words; never reset
};
} // namespace syd
