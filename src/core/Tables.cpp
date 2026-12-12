#include "Tables.h"

#include "Fixed.h"
#include "Params.h" // kFs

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
}

const Tables& Tables::get()
{
    static const Tables t;
    return t;
}
} // namespace syd
