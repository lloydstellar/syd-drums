// The click generator of one channel (docs/spec/click.md).
#pragma once

#include <cstdint>

namespace syd
{
class Click
{
public:
    Click() { set(0, 0); }

    // Click Type 0..35 and Click Level 0..50. Recomputes the per-type settings and the level
    // folded into the filter numerator (click.md 2.2). The engine decides when (hit or live).
    void set(int type, int level);

    void trigger(int32_t v);         // note start with velocity v (Q15, after the curve)
    int32_t process(int32_t noise); // per frame; returns y, which the tail adds in the next frame

    void tickF2();  // Fs/2: pulse gate, excitation decay, chirp oscillators
    void tickF4();  // Fs/4: pulse countdown
    void tickF16(); // Fs/16: chirp glide

    int type() const { return type_; }
    int level() const { return level_; }
    int32_t output() const { return y_; }

    // State words, for tests and the comparison tools.
    struct State
    {
        int32_t es, en, x, y, pulse, cnt, env, incA, incB, phA, phB, osc;
    };
    State state() const { return { es_, en_, x_, y_, pulse_, cnt_, env_, incA_, incB_, phA_, phB_, osc_ }; }
    int32_t b0() const { return b0_; }
    int32_t b1() const { return b1_; }
    int32_t a1() const { return a1_; }

private:
    void glideIncrements();

    int type_ = 0, level_ = 0;
    // per-type settings (section 7) and derived words
    int32_t gA_ = 0, gB_ = 0, gC_ = 0, KD_ = 0, N_ = 0, base_ = 0, d1_ = 0, d2_ = 0, KS_ = 0;
    int32_t b0_ = 0, b1_ = 0, a1_ = 0;
    // state (section 3)
    int32_t es_ = 0, en_ = 0, x_ = 0, y_ = 0, pulse_ = 0, cnt_ = 0, env_ = 0;
    int32_t incA_ = 0, incB_ = 0, phA_ = 0, phB_ = 0, osc_ = 0;
};
} // namespace syd
