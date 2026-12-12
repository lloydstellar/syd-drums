#include "Output.h"

namespace syd
{
using namespace fx;

void OutputStage::setLevel(int ch, int level)
{
    level2_[size_t(ch)] = qsq(lin(level, 50, 655));
    updateTargets(ch);
}

void OutputStage::setPan(int ch, int p)
{
    const int wl = p <= 20 ? 20 : 40 - p;
    const int wr = p < 20 ? p : 20;
    panL_[size_t(ch)] = qsq(lin(wl, 20, 1638));
    panR_[size_t(ch)] = qsq(lin(wr, 20, 1638));
    updateTargets(ch);
}

void OutputStage::setMaster(int m)
{
    master_ = qsq(lin(m, 127, 258));
    for (int ch = 0; ch < kNumChannels; ++ch)
        updateTargets(ch);
}

void OutputStage::setMuted(int ch, bool muted)
{
    muted_[size_t(ch)] = muted;
    updateTargets(ch);
}

void OutputStage::updateTargets(int ch)
{
    const size_t c = size_t(ch);
    const int32_t g = muted_[c] ? 0 : qmul(level2_[c], master_);
    targetL_[c] = qmul(g, panL_[c]);
    targetR_[c] = qmul(g, panR_[c]);
}

int32_t OutputStage::smooth(int32_t y, int32_t target, bool reference)
{
    if (reference)
    {
        // floor((128 * T + 32640 * y) / 32768): settles at T - 255 when rising
        const int64_t s = int64_t(128) * target + int64_t(32640) * y;
        return int32_t(s >> 15);
    }
    // Step rounded away from zero, so the target is always reached.
    const int32_t d = target - y;
    if (d > 0)
        return y + (d + 255) / 256;
    if (d < 0)
        return y - ((-d) + 255) / 256;
    return y;
}

void OutputStage::tickSmoothers()
{
    for (size_t c = 0; c < size_t(kNumChannels); ++c)
    {
        gainL_[c] = smooth(gainL_[c], targetL_[c], reference_);
        gainR_[c] = smooth(gainR_[c], targetR_[c], reference_);
    }
}

void OutputStage::mix(const std::array<Acc, kNumChannels>& y, const std::array<int, kNumChannels>& bus,
                      std::array<std::array<int32_t, 2>, kNumBuses>& out) const
{
    std::array<std::array<Acc, 2>, kNumBuses> acc {};
    for (size_t c = 0; c < size_t(kNumChannels); ++c)
    {
        auto& a = acc[size_t(bus[c])];
        a[0] = add(a[0], dmul(gainL_[c], y[c]));
        a[1] = add(a[1], dmul(gainR_[c], y[c]));
    }
    for (size_t b = 0; b < size_t(kNumBuses); ++b)
        for (int s = 0; s < 2; ++s)
            out[b][size_t(s)] = int32_t(W(shr(acc[b][size_t(s)], -3)));
}
} // namespace syd
