// Word-level helpers (docs/spec/README.md conventions, effects-and-output.md section 0).

#include "Check.h"
#include "Fixed.h"

#include <random>

using namespace syd::fx;

TEST(fixed_rounding_is_convergent)
{
    CHECK(rnd(0x8000) == 0, "half rounds to even (0)");
    CHECK(rnd(0x18000) == 2, "half rounds to even (2)");
    CHECK(rnd(0x8001) == 1, "above half rounds up");
    CHECK(rnd(0x7FFF) == 0, "below half rounds down");
    CHECK(rnd(-0x8000) == 0, "-0.5 rounds to 0");
    CHECK(rnd(-0x18000) == -2, "-1.5 rounds to -2");
    CHECK(rs(Acc(40000) << 16) == 32767, "rs saturates");
    CHECK(ts(-1) == -1, "ts truncates towards minus infinity");
}

TEST(fixed_q15_products)
{
    CHECK(qmul(26208, 29184) == 23342, "spec tie example (noise.md 5.2): %d", qmul(26208, 29184));
    CHECK(qsq(32767) == 32766, "qsq(32767) = %d", qsq(32767));
    CHECK(qmul(-32768, -32768) == 32767, "-1 x -1 saturates");
    CHECK(qmul(16384, 16384) == 8192, "0.5 x 0.5");
    CHECK(lin(50, 50, 655) == 32767 && lin(49, 50, 655) == 32095, "lin ramp");
}

TEST(fixed_accumulator_saturation)
{
    CHECK(add(kAccMax, 1) == kAccMax, "positive limit");
    CHECK(add(kAccMin, -1) == kAccMin, "negative limit");
    CHECK(shr(Acc(1) << 38, -3) == kAccMax, "left shift saturates");
    CHECK(shr(-1, 1) == -1, "arithmetic right shift");
    CHECK(shr(Acc(5) << 20, 16) == 80, "right shift by 16");
}

TEST(fixed_word_pair)
{
    // Above full scale: the high word clamps, the low word keeps its raw bits.
    CHECK(W(Acc(0x80001234)) == Acc(0x7FFF1234), "W above +1.0");
    CHECK(W(-(Acc(1) << 33)) == -Acc(0x80000000), "W below -1.0");
    CHECK(W(-5) == -5, "W of a small negative value");
    CHECK(hi(-5) == -1 && lo(-5) == 0xFFFB, "hi/lo of -5");
}

TEST(fixed_dmul_matches_definition)
{
    // dmul(c, X) = floor(c * lo(X) / 2^15) + 2 * c * hi(X), checked against an independent
    // floor division on random coefficients and 32-bit words.
    std::mt19937_64 rng(1);
    int bad = 0;
    for (int i = 0; i < 100000; ++i)
    {
        const int32_t c = int32_t(rng() % 65536) - (i & 1 ? 32768 : 0); // signed and unsigned ranges
        const Acc x = Acc(int32_t(uint32_t(rng())));
        const int64_t p = int64_t(c) * lo(x);
        const int64_t fl = p >= 0 ? p / 32768 : -((-p + 32767) / 32768);
        if (dmul(c, x) != fl + 2 * int64_t(c) * hi(x))
            ++bad;
    }
    CHECK(bad == 0, "%d mismatches", bad);
    CHECK(dmul(32767, Acc(1) << 30) == (Acc(1) << 30) - (Acc(1) << 15), "about c * X / 32768");
}
