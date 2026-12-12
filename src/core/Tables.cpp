#include "Tables.h"

#include "Fixed.h"
#include "Params.h" // kFs

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>

namespace syd
{
namespace
{
// Round half to even, as the spec's "round". The tables are evaluated in double precision,
// in the order the spec writes the formulas.
int32_t roundEven(double x) { return int32_t(std::nearbyint(x)); }

// Chebyshev sum c0*T0(t) + c1*T1(t) + ... with T(n+1) = 2t*Tn - T(n-1).
template <size_t N>
double cheb(const double (&c)[N], double t)
{
    double b0 = 1.0, b1 = t;
    double s = c[0] + c[1] * t;
    for (size_t i = 2; i < N; ++i)
    {
        const double b2 = 2 * t * b1 - b0;
        b0 = b1;
        b1 = b2;
        s += c[i] * b1;
    }
    return s;
}

// Plain polynomial c0 + c1*s + c2*s^2 + ...
template <size_t N>
double poly(const double (&c)[N], double s)
{
    double sum = 0.0;
    for (size_t i = 0; i < N; ++i)
        sum += c[i] * std::pow(s, double(i));
    return sum;
}

int correction(int index, std::initializer_list<std::pair<int, int>> list)
{
    for (auto& [i, d] : list)
        if (i == index)
            return d;
    return 0;
}

// Fitted constants from effects-and-output.md 3.4.
constexpr double kDrive[] = { 19146.95857, 16693.29019, -2877.342,     -1063.032314,
                              675.9523549, -89.55592925, -50.87945517, 29.25663926,
                              -5.190640424, -1.249605838, 1.033718603, -0.2559861529 };
constexpr double kMakeup[] = { 9.104272681,     -0.3693533518,   0.2765255212,     -0.1731968567,
                               0.09221348489,   -0.04237338077,  0.017066243,      -0.006095500431,
                               0.001949024805,  -0.0005710990321, 0.0001421883172, -4.572888152e-05 };
constexpr double kShaperNeg[] = { -20469.16757, 16663.43832,  4477.030735,  -318.7485792, -362.1561828,
                                  55.46384026,  -35.7294652,  -19.77686622, 5.978651644,  5.257940435,
                                  -0.5667521488, -1.274272819, 0.7092044569 };
constexpr double kShaperPos[] = { 7829.540008,  4081.421534,  -2334.613414,  1137.973537,   -417.7393178,
                                  -22.32973337, 100.6769,     -62.50561442,  -56.03388549,  -14.3527688,
                                  -1.875720614, -0.1178960566, 0.1384225406 };

// EQ band weight K, effects-and-output.md 5.2: four polynomial segments in s = (g - g0) / 12.
constexpr double kK0[] = { -3856.137363, -1.705294706, 1082.085914, -311.1608392 };
constexpr double kK12[] = { -3087.010989, 1234.027972, 1852.939061 };
constexpr double kK24[] = { -0.4734970913, 4958.957278, 3884.083093, -3504.098725, 849.7836281 };
constexpr double kK36[] = { 6187.871041, 5596.020156, 14458.34019, -16707.29494, 7043.323734, -1278.407239 };

// a and b of the EQ structure for centre f0 and quality Q (effects-and-output.md 5.1).
void eqAB(double f0, double q, double& a, double& b)
{
    const double pi = 3.141592653589793;
    const double w0 = 2 * pi * f0 / kFs;
    const double alpha = std::sin(w0) / (2 * q);
    a = 2 * std::sin(w0 / 2) / std::sqrt(1 + alpha);
    b = 2 * alpha / ((1 + alpha) * a);
}
} // namespace

double Tables::eqFreqLo(int f) { return 187.358977 * std::pow(1.0867358333, double(f)) - 137.953441; }
double Tables::eqFreqHi(int f) { return 187.3628 * std::pow(1.086735, double(f)) - 137.9309; }

double Tables::filterFreq(int i) { return 50 + (17050.0 / 63.0) * (std::pow(64.0, i / 511.0) - 1); }

int32_t envPeakFactor(int32_t n)
{
    using namespace fx;
    if (n <= 4)
        return Tables::get().peakSmall[size_t(n < 0 ? 0 : n)];
    const int32_t x = sat16(-135812 / n); // truncating division, a 16-bit quotient
    const int32_t x2 = qmul(x, x), x3 = qmul(x, x2), x4 = qmul(x2, x2), x5 = qmul(x2, x3);
    const int32_t x6 = qmul(x, x5), x7 = qmul(x, x6);
    Acc a = Acc(1) << 31;
    for (const Acc t : { Acc(x) * 65536, P(x2, 16384), P(x3, 5461), P(x4, 1365), P(x5, 273), P(x, x6), P(x, x7) })
        a = add(a, t);
    return rs(a);
}

Tables::Tables()
{
    // Sine (tone-common.md 13): first quarter from the formula, the rest by symmetry.
    for (int n = 0; n <= 512; ++n)
    {
        const double v = std::floor(32768.0 * std::sin(2 * 3.141592653589793 * n / 2048.0));
        sine[size_t(n)] = int16_t(v > 32767 ? 32767 : v);
    }
    for (int n = 0; n <= 512; ++n)
        sine[size_t(1024 - n)] = sine[size_t(n)];
    for (int n = 0; n <= 1024; ++n)
        sine[size_t(1024 + n)] = int16_t(-sine[size_t(1024 - n)]);

    for (int a = 1; a <= 50; ++a)
    {
        ringInc[size_t(a)] = roundEven(8.96453 * std::pow(1.1274458, double(a)) - 8.37823);
        drive[size_t(a)] = roundEven(cheb(kDrive, (a - 1) / 24.5 - 1)) - (a == 4 ? 1 : 0);
        makeup[size_t(a)] = a == 1 ? 32767 : roundEven(std::exp(cheb(kMakeup, (a - 2) / 24.0 - 1))) - (a == 12 ? 1 : 0);
        const int32_t x = a == 50 ? 0 : 32767 - 655 * a;
        holdRate[size_t(a)] = fx::qmul(fx::qsq(x), 32500) + 267;
    }

    for (int k = 0; k <= 128; ++k)
        shaper[size_t(k)] = roundEven(cheb(kShaperNeg, k / 64.0 - 1))
                            + correction(k, { { 48, -1 }, { 120, -1 }, { 54, 1 }, { 85, 1 } });
    for (int k = 129; k <= 256; ++k)
        shaper[size_t(k)] = roundEven(cheb(kShaperPos, (k - 128) / 64.0 - 1))
                            + correction(k, { { 130, 1 }, { 151, 1 }, { 155, -1 }, { 176, -1 }, { 189, -1 },
                                              { 225, -1 }, { 227, -1 } });

    for (int f = 0; f <= 50; ++f)
    {
        double a, b;
        eqAB(eqFreqLo(f), 0.5, a, b);
        eqAlo[size_t(f)] = roundEven(16384 * a);
        eqBlo[size_t(f)] = roundEven(16384 * b);
        eqAB(eqFreqHi(f), 2.0, a, b);
        eqAhi[size_t(f)] = roundEven(16384 * a) + correction(f, { { 5, -1 }, { 32, -1 }, { 31, 1 }, { 47, 1 }, { 50, 1 } });
        eqBhi[size_t(f)] = roundEven(16384 * b);
    }

    for (int g = 0; g <= 48; ++g)
    {
        double k;
        if (g < 12)
            k = poly(kK0, g / 12.0);
        else if (g < 24)
            k = poly(kK12, (g - 12) / 12.0);
        else if (g < 36)
            k = poly(kK24, (g - 24) / 12.0);
        else
            k = poly(kK36, (g - 36) / 12.0);
        eqK[size_t(g)] = roundEven(k) + correction(g, { { 19, 1 }, { 29, 1 }, { 34, 1 }, { 45, 1 }, { 25, -1 }, { 31, -1 } });
        eqD[size_t(g)] = g <= 24 ? 8231 : roundEven(32768 * std::pow(10.0, -0.6 - (g - 24) / 40.0));
    }

    // Noise envelope (envelopes.md 2).
    const double f2 = kFs / 2;
    for (int d = 0; d <= 50; ++d)
    {
        const double tau = 38.0859375 + 673.91886 * (std::pow(1.1146037952, double(d)) - 1);
        decayLen[size_t(d)] = roundEven(tau);
        gateHold[size_t(d)] = roundEven(tau / 16);
        linSlope[size_t(d)] = roundEven(4294967296.0 / tau);
        expIndex[size_t(d)] = std::min(32767, roundEven(0.2150915 * tau));
    }
    expCoef[0] = 3500;
    for (int i = 1; i <= 1024; ++i)
        expCoef[size_t(i)] = roundEven(1802 / (i + 0.0278));
    attackSlope[0] = 980612377;
    for (int a = 1; a <= 50; ++a)
    {
        const double tau = 4.7607421875 + 384.65847 * (std::pow(1.096478190142, double(a)) - 1);
        attackSlope[size_t(a)] = roundEven(2147483648.0 / tau);
    }
    for (int a = 0; a <= 50; ++a)
    {
        const double f = 15 + 185 * (std::pow(1.05, double(a)) - 1) / (std::pow(1.05, 50.0) - 1);
        rateSlope[size_t(a)] = roundEven(2147483648.0 * f / f2);
        ratePeriod[size_t(a)] = roundEven(f2 / f);
    }
    peakSmall[0] = 1;
    for (int n = 1; n <= 4; ++n)
        peakSmall[size_t(n)] = roundEven(32768 * std::pow(10.0, -1.8 / n));

    // Noise filter (noise.md 5.5).
    for (int i = 0; i < 512; ++i)
    {
        const double g = std::tan(3.141592653589793 * filterFreq(i) / kFs);
        int e = 0;
        while (g * std::ldexp(1.0, e) >= 1)
            --e;
        while (g * std::ldexp(1.0, e) < 0.5)
            ++e;
        poleExp[size_t(i)] = e;
        poleMant[size_t(i)] = roundEven(g * std::ldexp(1.0, e) * 32768);
    }
    for (int j = 0; j <= 512; ++j)
        invSqrt[size_t(j)] = std::min(32767, roundEven(32768 / std::sqrt(1 + j / 8.0)));

    // Velocity curves (voice.md 3.2).
    for (int c = 0; c < 5; ++c)
        for (int i = 0; i <= 32; ++i)
        {
            const double x = std::min(i, 31) / 31.0;
            double g = 0;
            switch (c)
            {
            case 0: g = std::log(1 + 5 * x) / std::log(6.0); break;
            case 1: g = std::log(1 + 40 * x) / std::log(41.0); break;
            case 2: g = std::log(1 + 450 * x) / std::log(451.0); break;
            case 3: g = 0.3 + 0.7 * x; break;
            default: g = 0.6 + 0.4 * x; break;
            }
            velCurve[size_t(c)][size_t(i)] = std::min(32767, roundEven(32768 * g));
        }

    // Echo feedback (echo.md 3).
    echoFeedback[0] = 0;
    for (int k = 1; k <= 20; ++k)
        echoFeedback[size_t(k)] = roundEven(28622.2782 - 29549.8399 * std::pow(0.833259, double(k)));
}

const Tables& Tables::get()
{
    static const Tables t;
    return t;
}
} // namespace syd
