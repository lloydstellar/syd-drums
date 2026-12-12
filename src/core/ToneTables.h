// Lookup tables of the tone models, generated once from the formulas of docs/spec/tone-*.md.
// Where the spec gives a fitted function, the fit is evaluated here; nothing is copied.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace syd
{
// A pseudo-float (e, m): value m / 32768 * 2^-e (tone-common.md 1.1).
struct PFloat
{
    int32_t e = 0, m = 0;
};

struct ToneTables
{
    // Base increments (tone-common.md 3.2): [0] the semitone curve of most waves, [1] C1/C2
    // (linear), [2] C3 (64 steps per octave).
    std::array<std::array<int32_t, 256>, 3> baseInc {};
    std::array<int32_t, 256> c3Limit {};     // C3 bend limit (tone-common 3.4)
    std::array<PFloat, 101> bend {};         // Bend raw 0..100 (tone-common 3.4)
    std::array<int32_t, 51> bendCoef {};     // BendCoef(Bend Time) (3.5)
    std::array<int32_t, 51> punchRate {};    // PunchRate(Decay) (5.2)
    std::array<int32_t, 1024> asin {};       // arcsine table, centre 512 (13)
    std::array<int32_t, 100> detune {};      // A2..A5 detune word Dt(Spectra) (tone-analog 3)
    std::array<int32_t, 256> track {};       // analog timbre key tracking Track(Pitch) (tone-analog 5)
    std::array<int32_t, 100> shift {};       // overtone shift S1 = Shift(Spectra) (tone-partials 3)
    std::array<int32_t, 100> stretch {};     // stretch word T2(Spectra) (tone-partials 3)
    std::array<int32_t, 100> fmRatio {};     // FM Ratio(Spectra) (tone-fm 2)
    std::array<int32_t, 100> ringRatio {};   // r1/r2 modulator Rm(Spectra) (tone-tbridge-ring 3)
    std::array<PFloat, 128> roll {};         // partial rolloff Roll[i] (tone-partials 4)
    std::array<PFloat, 51> timbDecT {}, timbDecR {}; // Timb Dec factor fT = q, fR = 1/q (tone-partials 5)
    std::array<int32_t, 51> xfade0 {}, xfade1 {};   // t1 crossfade X0, X1 (tone-tbridge-ring 4)
    std::array<int32_t, 100> resC2 {}, resC3 {};     // C1/C2 resonator pair (tone-cymbal 4)

    static const ToneTables& get(); // built on first use
    ToneTables();
};

// Wave codes 0..40 and their models (tone-common.md 2).
enum class ToneModel : uint8_t
{
    A1, A2, A3, A4, A5, A6, // analog
    T1,                     // t-bridge
    Ring,                   // r1, r2
    FmChain,                // F1, F5, F6
    FmStack,                // F2, F3, F4, C3
    Cymbal,                 // C1, C2
    H1,                     // partial bank with two partials
    Bank,                   // H2..H7, P1..P4, d1..d11
};

ToneModel toneModelOfCode(int code);

// Per-wave design data of the partial bank, the ring waves, the cymbals and the FM waves
// (tone-partials.md 9, tone-tbridge-ring.md 5, tone-cymbal.md 3, tone-fm.md 3 and 4).
struct BankWave
{
    int n;        // partial count
    int kind;     // Spectra mode: 1 = overtone shift, 2 = stretch
    int w1;       // output attenuation
    int16_t a[16]; // frequency steps a_1..a_15 at [1..15]
    int16_t b[16]; // strike amplitudes b_0..b_15
};
const BankWave& bankWave(int code); // codes 0..20 and 27

const int16_t* ringSteps(int code);   // a_1..a_9 at [1..9], codes 38, 39
const int16_t* cymbalSteps(int code); // a_1..a_5 at [1..5], codes 21, 22
} // namespace syd
