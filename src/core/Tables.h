// Lookup tables, generated once at startup from the spec's formulas: channel tail
// (docs/spec/effects-and-output.md 3.4 and 5.2), sine (tone-common.md 13), noise envelope time
// tables (envelopes.md 2), noise filter coefficients (noise.md 5.5), velocity curves (voice.md 3.2)
// and echo feedback (echo.md 3). Where the spec gives a fitted function plus a list of one-step
// corrections, both are applied here.
#pragma once

#include <array>
#include <cstdint>

namespace syd
{
struct Tables
{
    std::array<int16_t, 2049> sine {};   // one cycle over 2048 entries, s[2048] = s[0]

    // Distortion, index = Dist Amount 0..50 (entry 0 unused, the amount 0 is a bypass).
    std::array<int32_t, 51> ringInc {};
    std::array<int32_t, 51> drive {};
    std::array<int32_t, 51> makeup {};
    std::array<int32_t, 51> holdRate {}; // S&H phase increment R(a)
    std::array<int32_t, 257> shaper {};  // waveshaper curve T[0..256]

    // EQ, index = EQ Freq 0..50: coefficient sets for Q = 0.5 (lo) and Q = 2 (hi).
    std::array<int32_t, 51> eqAlo {}, eqBlo {}, eqAhi {}, eqBhi {};
    // EQ, index = EQ Gain 0..48: band weight K and direct gain D.
    std::array<int32_t, 49> eqK {}, eqD {};

    // Noise envelope time tables, index = Decay / Attack / Rate value 0..50 (envelopes.md 2).
    std::array<int32_t, 51> decayLen {};    // DL, ticks
    std::array<int32_t, 51> gateHold {};    // GS, Fs/32 steps
    std::array<int32_t, 51> linSlope {};    // LS = round(2^32 / tau)
    std::array<int32_t, 51> expIndex {};    // XI
    std::array<int32_t, 1025> expCoef {};   // K
    std::array<int32_t, 51> attackSlope {}; // AS
    std::array<int32_t, 51> rateSlope {};   // r
    std::array<int32_t, 51> ratePeriod {};  // Pd, ticks
    std::array<int32_t, 5> peakSmall {};    // E(0..4)

    // Noise filter pole coefficient g(i) = gm * 2^-ge / 32768 for the cutoff index i = 0..511, and
    // the interpolated inverse square root isq[0..512] (noise.md 5.5).
    std::array<int32_t, 512> poleMant {}, poleExp {};
    std::array<int32_t, 513> invSqrt {};

    // Velocity curves LOG 1..3, OFFSET 1..2 (curve index 1..5 -> [0..4]), 33 points each.
    std::array<std::array<int32_t, 33>, 5> velCurve {};

    // Echo feedback fb(0..20), Q15.
    std::array<int32_t, 21> echoFeedback {};

    static const Tables& get(); // built on first use
    Tables();

    // Centre frequencies of the two EQ coefficient sets, in Hz.
    static double eqFreqLo(int f);
    static double eqFreqHi(int f);

    // Noise filter cutoff fc(i) in Hz for the index 0..511.
    static double filterFreq(int i);
};

// Peak factor E(n) of the LFO/CLP exponential types (envelopes.md 2.5), n >= 0.
int32_t envPeakFactor(int32_t n);
} // namespace syd
