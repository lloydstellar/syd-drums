// Lookup tables of the channel tail, generated once at startup from the spec's formulas
// (docs/spec/effects-and-output.md 3.4 and 5.2, tone-common.md 13). Where the spec gives a fitted
// function plus a list of one-step corrections, both are applied here.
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

    static const Tables& get(); // built on first use
    Tables();

    // Centre frequencies of the two EQ coefficient sets, in Hz.
    static double eqFreqLo(int f);
    static double eqFreqHi(int f);
};
} // namespace syd
