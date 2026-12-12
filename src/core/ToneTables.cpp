#include "ToneTables.h"

#include "Params.h" // kFs

#include <cmath>

namespace syd
{
namespace
{
constexpr double kPi = 3.141592653589793;

int32_t roundEven(double x) { return int32_t(std::nearbyint(x)); }

// Partial bank design data (tone-partials.md 9): codes 0..20, then code 27 (d9) at index 21.
// a = frequency steps a_1..a_15 at [1..15], b = strike amplitudes b_0..b_15.
const BankWave kBank[22] = {
    { 2, 1, 0, { 0, 32767, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
      { 32767, 32767, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } }, // 0: H1
    { 16, 2, 2, { 0, 32767, 16384, 10923, 8192, 6554, 5461, 4681, 4096, 3641, 3277, 2979, 2731, 2521, 2341, 2185 },
      { 32767, 16423, 11627, 8231, 6538, 5193, 4629, 4125, 3677, 3277, 2920, 2603, 2320, 2068, 1642, 1464 } }, // 1: H2
    { 16, 2, 2, { 0, 32767, 32767, 16384, 10923, 8192, 6554, 5461, 4681, 4096, 3641, 3277, 2979, 2731, 2521, 2341 },
      { 32767, 16423, 11627, 8231, 6538, 5193, 4629, 4125, 3677, 3277, 2920, 2603, 2320, 2068, 1642, 1464 } }, // 2: H3
    { 16, 2, 2, { 0, 32767, 16384, 21845, 13107, 9362, 7282, 5958, 5041, 4369, 3855, 3449, 3121, 2849, 2621, 2427 },
      { 32767, 0, 16423, 11627, 8231, 6538, 5193, 4629, 4125, 3677, 3277, 2920, 2603, 2320, 2068, 1642 } }, // 3: H4
    { 16, 2, 2, { 0, 16384, 10923, 8192, 6554, 5461, 4681, 4096, 3641, 3277, 2979, 2731, 2521, 2341, 2185, 2048 },
      { 32767, 16423, 11627, 8231, 6538, 5193, 4629, 4125, 3677, 3277, 2920, 2603, 2320, 2068, 1642, 1464 } }, // 4: H5
    { 16, 2, 2, { 0, 8908, 8505, 8341, 8548, 8537, 8565, 8528, 8521, 8503, 8567, 8513, 8496, 8522, 8517, 8512 },
      { 32767, 16423, 11627, 8231, 6538, 5193, 4629, 4125, 3677, 3277, 2920, 2603, 2320, 2068, 1642, 1464 } }, // 5: H6
    { 16, 2, 2, { 0, 11028, 10844, 10982, 11011, 10923, 10947, 10941, 11048, 10954, 10977, 10964, 10967, 10979, 10972, 10971 },
      { 32767, 16423, 11627, 8231, 6538, 5193, 4629, 4125, 3677, 3277, 2920, 2603, 2320, 2068, 1642, 1464 } }, // 6: H7
    { 16, 1, 0, { 0, 14418, 12971, 2445, 1062, 7053, 9431, 1221, 5884, 3760, 5989, 466, 2755, 423, 3136, 1049 },
      { 32767, 5193, 654, 654, 583, 1163, 1642, 2320, 1642, 924, 519, 583, 368, 368, 207, 184 } }, // 7: d1
    { 16, 1, 0, { 0, 23921, 1515, 29871, 6251, 4533, 3773, 689, 7916, 4646, 1428, 2986, 1445, 3022, 2233, 1872 },
      { 32767, 4629, 4629, 3677, 924, 1036, 654, 368, 292, 463, 328, 260, 146, 260, 73, 65 } }, // 8: d2
    { 16, 1, 0, { 0, 22464, 734, 30017, 6304, 4449, 4563, 4612, 2943, 683, 5355, 3069, 2981, 1447, 2221, 1442 },
      { 32767, 10362, 5827, 3677, 1642, 368, 654, 260, 823, 368, 260, 368, 146, 260, 82, 46 } }, // 9: d3
    { 16, 1, 0, { 0, 16384, 18350, 17644, 10832, 6978, 6768, 2992, 3512, 1896, 2816, 3705, 3510, 1421, 2960, 2763 },
      { 32767, 0, 8231, 4125, 2068, 1305, 1036, 734, 654, 583, 519, 463, 413, 368, 328, 292 } }, // 10: d4
    { 16, 1, 1, { 0, 21955, 12754, 12570, 3369, 3610, 6170, 6666, 1458, 447, 2588, 970, 3668, 3879, 3707, 3724 },
      { 32767, 16423, 13045, 10362, 8231, 6538, 5193, 4125, 3277, 2603, 2068, 1843, 1464, 1163, 1036, 924 } }, // 11: d5
    { 16, 1, 1, { 0, 20098, 14218, 850, 13439, 457, 8691, 2239, 4334, 3029, 2310, 3453, 4783, 6020, 288, 1712 },
      { 23197, 4125, 9235, 7335, 7335, 7335, 5193, 5193, 3676, 3676, 3277, 2920, 2920, 2067, 1842, 1642 } }, // 12: d6
    { 16, 1, 0, { 0, 15729, 10406, 9410, 2480, 4005, 7570, 1669, 5266, 5905, 2563, 2094, 3617, 1054, 4827, 3560 },
      { 32767, 11627, 5827, 4629, 2320, 1464, 1305, 1036, 924, 734, 654, 519, 413, 328, 260, 184 } }, // 13: d7
    { 16, 1, 0, { 0, 19005, 2074, 11313, 1305, 7669, 7119, 3063, 2801, 2581, 2755, 3879, 6279, 1656, 2866, 2592 },
      { 32767, 10362, 5827, 4125, 2920, 2320, 1305, 924, 734, 654, 583, 463, 413, 368, 328, 260 } }, // 14: d8
    { 16, 1, 1, { 0, 31775, 16636, 11034, 8380, 19820, 7385, 3343, 20497, 15833, 1830, 469, 10697, 483, 6347, 598 },
      { 32767, 328, 1036, 9235, 1163, 1642, 11627, 1163, 583, 292, 164, 116, 92, 52, 29, 29 } }, // 15: P1
    { 16, 1, 1, { 0, 31457, 32767, 8922, 13107, 16805, 26053, 13497, 12465, 10755, 9316, 8166, 7263, 6380, 6165, 5309 },
      { 32767, 1036, 18427, 0, 0, 9235, 734, 3277, 1843, 463, 130, 232, 146, 33, 15, 15 } }, // 16: P2
    { 16, 1, 0, { 0, 32569, 16683, 10923, 12721, 25191, 12861, 10387, 6315, 1857, 6973, 2434, 2142, 3613, 6624, 751 },
      { 32767, 463, 368, 14637, 184, 232, 823, 207, 146, 52, 52, 92, 26, 26, 21, 15 } }, // 17: P3
    { 14, 1, 1, { 0, 29491, 14314, 31568, 21336, 32767, 10822, 19971, 15164, 6026, 5435, 5081, 9634, 4051, 0, 0 },
      { 32767, 0, 16423, 10362, 6538, 4629, 3277, 2068, 1464, 1036, 734, 519, 413, 328, 0, 0 } }, // 18: P4
    { 16, 1, 0, { 0, 16225, 3617, 12360, 487, 3016, 502, 4822, 3234, 4954, 3196, 388, 537, 5889, 608, 1037 },
      { 32767, 2920, 10362, 924, 924, 823, 823, 463, 1036, 413, 184, 164, 164, 184, 184, 232 } }, // 19: d10
    { 16, 1, 0, { 0, 9667, 9489, 981, 11526, 3312, 4992, 3277, 959, 2207, 3906, 3080, 3678, 3881, 1690, 2869 },
      { 32767, 5827, 5827, 2603, 2320, 1036, 654, 232, 260, 104, 65, 146, 41, 37, 37, 33 } }, // 20: d11
    { 16, 1, 0, { 0, 9667, 9489, 981, 11526, 3312, 4992, 3277, 959, 2207, 3906, 3080, 3678, 3881, 1690, 2869 },
      { 32767, 5827, 5827, 2920, 2603, 1305, 823, 328, 368, 164, 104, 260, 92, 82, 73, 65 } }, // 27: d9
};

// r1, r2 frequency steps (tone-tbridge-ring.md 5) and C1, C2 (tone-cymbal.md 3).
const int16_t kRing[2][10] = { { 0, 15729, 17934, 14738, 17568, 15420, 17258, 15740, 16916, 15683 },
                               { 0, 32767, 32767, 32767, 20480, 15124, 12072, 10082, 9156, 7910 } };
const int16_t kCymbal[2][6] = { { 0, 11385, 3847, 6271, 9805, 2105 }, { 0, 18521, 3186, 13190, 1242, 11683 } };

// Timb Dec factor log2 q(td), piecewise polynomial (tone-partials.md 5).
double timbDecLog(int td)
{
    static const double c0[] = { -5.999993, 4.06763, 0.373193, -0.117519, 0.093623, -0.334173, 0.064745 };
    static const double c1[] = { -1.852472, 5.328175, -3.784412, -5.294851, 0.368211, 29.869897, -49.388106, 32.597068, -8.047081 };
    static const double c2[] = { -0.203455, 0.199036, -0.016791, 0.03437, -0.013189 };
    const double* c;
    int n;
    double x;
    if (td <= 11)
        c = c0, n = 7, x = td / 12.0;
    else if (td <= 29)
        c = c1, n = 9, x = (td - 12) / 18.0;
    else
        c = c2, n = 5, x = (td - 30) / 20.0;
    double s = 0, p = 1;
    for (int i = 0; i < n; ++i, p *= x)
        s += c[i] * p;
    return s;
}

// One-step corrections of the Timb Dec factor fit (tone-partials.md 5): Timb Dec value and the
// amount added to the rounded mantissa of fT and of fR.
constexpr int kTimbDecCorrT[][2] = { { 5, 1 },   { 10, 1 },  { 11, -1 }, { 15, -1 }, { 18, 1 },  { 20, -1 }, { 22, 1 },
                                     { 23, 1 },  { 25, -1 }, { 27, 1 },  { 28, 1 },  { 29, -1 }, { 30, -1 }, { 31, 1 },
                                     { 32, 1 },  { 35, -1 }, { 37, -1 }, { 38, -1 }, { 40, 1 },  { 42, 1 },  { 47, -1 } };
constexpr int kTimbDecCorrR[][2] = { { 1, 1 },   { 2, 1 },   { 4, -1 },  { 5, -1 },  { 9, -1 },  { 12, 1 },  { 13, -1 },
                                     { 16, -1 }, { 17, -1 }, { 19, 1 },  { 20, 1 },  { 22, -1 }, { 23, -1 }, { 25, 1 },
                                     { 28, -1 }, { 29, 1 },  { 30, 1 },  { 31, -1 }, { 32, -2 }, { 36, 1 },  { 40, -1 },
                                     { 41, -1 }, { 42, -1 }, { 44, -1 }, { 45, -1 } };

// One-step corrections of the C1/C2 resonator fits (tone-cymbal.md 4): Spectra value and amount.
constexpr int kResCorrC2[][2] = { { 55, 1 }, { 57, 1 }, { 77, -1 }, { 88, 1 }, { 90, 1 }, { 98, -1 } };
constexpr int kResCorrC3[][2] = { { 7, 1 },   { 8, 1 },   { 14, 1 },  { 23, -1 }, { 25, -1 }, { 40, 1 }, { 46, 1 }, { 47, 1 },
                                  { 68, -1 }, { 69, -1 }, { 77, -1 }, { 78, -1 }, { 89, 1 },  { 90, 1 }, { 92, 1 } };

template <size_t N>
int correctionOf(const int (&list)[N][2], int index)
{
    for (const auto& c : list)
        if (c[0] == index)
            return c[1];
    return 0;
}

// A pseudo-float with 16384 <= |m| <= 32767 (or e capped at emax) for the value v.
PFloat normalised(double v, int emax)
{
    for (int e = emax; e > -40; --e)
    {
        const int32_t m = roundEven(v * std::ldexp(32768.0, e));
        if (m >= -32767 && m <= 32767)
            return { e, m };
    }
    return { 0, 0 };
}
} // namespace

ToneTables::ToneTables()
{
    for (int i = 0; i < 256; ++i)
    {
        baseInc[0][size_t(i)] = roundEven(65536 * 440 * std::pow(2.0, (i / 2.0 - 69) / 12) / kFs);
        baseInc[1][size_t(i)] = roundEven(224 + 800.0 * i / 255);
        baseInc[2][size_t(i)] = roundEven(65536 * 440 * std::pow(2.0, -5.0 / 12) * std::pow(2.0, i / 64.0) / kFs);
        c3Limit[size_t(i)] = roundEven(32 * (32768.0 / baseInc[2][size_t(i)] - 1));
        const double fp = 440 * std::pow(2.0, (i / 2.0 - 69) / 12);
        track[size_t(i)] = int32_t(std::floor(32768 * (1 - std::exp(-2 * kPi * fp / kFs))));
    }

    for (int raw = 0; raw <= 100; ++raw)
    {
        if (raw == 50)
        {
            bend[size_t(raw)] = { 0, 0 };
            continue;
        }
        const double u = std::abs(raw - 50) / 50.0;
        const double B = raw > 50 ? std::pow(2.0, 9 * std::pow(u, 1.551)) - 1 : std::pow(2.0, -4 * std::pow(u, 1.55)) - 1;
        bend[size_t(raw)] = normalised(B / 1024, 16); // B = m / 32768 * 2^(10 - e)
    }

    for (int t = 0; t <= 50; ++t)
        bendCoef[size_t(t)] = roundEven(1654.93 - 32.771 * t + 24876.17 * std::pow(0.831761, double(t)));
    for (int d = 0; d <= 50; ++d)
    {
        const double tp = 0.002 + 0.198 * (std::pow(2.0, 0.08 * d) - 1) / 15;
        punchRate[size_t(d)] = roundEven(4294967296.0 / (kFs / 2 * tp));
    }
    for (int i = 0; i < 1024; ++i)
        asin[size_t(i)] = roundEven(65536 / (2 * kPi) * std::asin((i - 512) / 512.0));

    for (int s = 0; s < 100; ++s)
    {
        double r;
        if (s <= 35)
            r = std::pow(2.0, s / 12.0) / 8;
        else if (s <= 50)
            r = std::pow(2.0, (s - 50) / 180.0);
        else if (s <= 64)
            r = std::pow(2.0, (s - 50) / 168.0);
        else
            r = std::pow(2.0, (s - 63) / 12.0);
        detune[size_t(s)] = std::min(roundEven(4096 * r), 32767);
        shift[size_t(s)] = roundEven(1024 * (std::pow(2.0, (s - 50) / 24.0) - 1));
        if (s >= 50)
        {
            const int32_t x = int32_t(std::floor((s - 50) * 655 / 8.0));
            stretch[size_t(s)] = x + int32_t(std::nearbyint(2.0 * x * x / 65536.0)); // x + qmul(x, x), no ties here
        }
        else
            stretch[size_t(s)] = int32_t(std::floor(-431.0 * (50 - s) / 4));
        fmRatio[size_t(s)] = roundEven(1024 * std::pow(2.0, (s - 50) / 12.0));
        ringRatio[size_t(s)] = roundEven(4096 * std::pow(2.0, (s - 50) / 24.0));
        const double x = s / 99.0, x2 = x * x, x3 = x2 * x, x4 = x3 * x, x5 = x4 * x;
        resC2[size_t(s)] = roundEven(5134.946 + 11.8 * x + 19315.906 * x2 + 791.464 * x3 - 6050.954 * x4 + 1888.2 * x5)
                           + correctionOf(kResCorrC2, s);
        resC3[size_t(s)] = roundEven(9347.446 - 23.276 * x - 2430.844 * x2 - 698.693 * x3 - 163.486 * x4 - 124.815 * x5)
                           + correctionOf(kResCorrC3, s);
    }

    for (int i = 0; i < 128; ++i)
    {
        if (i < 64)
            roll[size_t(i)] = { 0, int32_t(std::floor(32768 * std::pow(10.0, (i - 64) * 6.0 / 64 / 20))) };
        else if (i == 64)
            roll[size_t(i)] = { 0, 32767 };
        else
            roll[size_t(i)] = { -1, int32_t(std::floor(16384 * std::pow(10.0, (i - 64) * 1.5 / 64 / 20))) };
    }

    for (int td = 0; td <= 50; ++td)
    {
        const double q = std::pow(2.0, timbDecLog(td));
        int eR = 0;
        while (roundEven(std::ldexp(32768.0, eR) / q) > 32767)
            --eR;
        while (roundEven(std::ldexp(32768.0, eR) / q) < 16384)
            ++eR;
        timbDecR[size_t(td)] = { eR, roundEven(std::ldexp(32768.0, eR) / q) + correctionOf(kTimbDecCorrR, td) };
        const int eT = -2 - eR;
        timbDecT[size_t(td)] = { eT, std::min(32767, roundEven(q * std::ldexp(32768.0, eT))) + correctionOf(kTimbDecCorrT, td) };
    }

    for (int k = 0; k <= 50; ++k)
    {
        xfade0[size_t(k)] = k <= 25 ? 32767 : roundEven(32768 * std::pow(10.0, -0.36 * (k - 25) / 20));
        if (k == 0)
            xfade1[size_t(k)] = 0;
        else if (k <= 25)
            xfade1[size_t(k)] = roundEven(32768 * std::pow(10.0, (-6 - 0.96 * (25 - k)) / 20));
        else
            xfade1[size_t(k)] = std::min(32767, roundEven(32768 * std::pow(10.0, -6.0 * (50 - k) / 25 / 20)));
    }
}

const ToneTables& ToneTables::get()
{
    static const ToneTables t;
    return t;
}

ToneModel toneModelOfCode(int code)
{
    switch (code)
    {
    case 0: return ToneModel::H1;
    case 21:
    case 22: return ToneModel::Cymbal;
    case 23: return ToneModel::A1;
    case 24: return ToneModel::A3;
    case 25: return ToneModel::A4;
    case 26: return ToneModel::A2;
    case 28:
    case 32:
    case 33: return ToneModel::FmChain;
    case 29:
    case 30:
    case 31:
    case 34: return ToneModel::FmStack;
    case 35: return ToneModel::T1;
    case 36: return ToneModel::A5;
    case 37: return ToneModel::A6;
    case 38:
    case 39: return ToneModel::Ring;
    default: return ToneModel::Bank; // 1..20, 27
    }
}

const BankWave& bankWave(int code) { return kBank[code == 27 ? 21 : (code < 0 || code > 20 ? 7 : code)]; }

const int16_t* ringSteps(int code) { return kRing[code == 39 ? 1 : 0]; }

const int16_t* cymbalSteps(int code) { return kCymbal[code == 22 ? 1 : 0]; }
} // namespace syd
