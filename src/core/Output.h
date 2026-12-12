// Level, pan, master, gain smoothing and the output sum with clipping and multi-out routing
// (docs/spec/effects-and-output.md sections 6, 7, 8 and 8.1; decision 17).
#pragma once

#include "Fixed.h"
#include "Params.h"

#include <array>
#include <cstdint>

namespace syd
{
constexpr int kNumBuses = 7; // 0 = MAIN, 1..6 = OUT 1..OUT 6

class OutputStage
{
public:
    // Reference mode uses the original smoother (rounds down, stops short of a rising target).
    explicit OutputStage(bool referenceSmoother = false) : reference_(referenceSmoother) {}

    void setLevel(int ch, int level);
    void setPan(int ch, int pan);
    void setMaster(int master);
    void setMuted(int ch, bool muted);

    // One step of the 12 smoothers (the Fs/4 task group of the global counter).
    void tickSmoothers();

    // Sums the previous frame's EQ outputs Y_c into the buses. bus[c] is the bus channel c
    // plays on (already resolved: a disabled bus means MAIN). out[b][0/1] = L/R output words.
    void mix(const std::array<fx::Acc, kNumChannels>& y, const std::array<int, kNumChannels>& bus,
             std::array<std::array<int32_t, 2>, kNumBuses>& out) const;

    int32_t targetL(int ch) const { return targetL_[size_t(ch)]; }
    int32_t targetR(int ch) const { return targetR_[size_t(ch)]; }
    int32_t gainL(int ch) const { return gainL_[size_t(ch)]; }
    int32_t gainR(int ch) const { return gainR_[size_t(ch)]; }

private:
    void updateTargets(int ch);
    static int32_t smooth(int32_t y, int32_t target, bool reference);

    bool reference_;
    int32_t master_ = 32767;
    std::array<int32_t, kNumChannels> level2_ {}, panL_ {}, panR_ {};
    std::array<bool, kNumChannels> muted_ {};
    std::array<int32_t, kNumChannels> targetL_ {}, targetR_ {};
    std::array<int32_t, kNumChannels> gainL_ {}, gainR_ {}; // smoothed, start at 0
};
} // namespace syd
