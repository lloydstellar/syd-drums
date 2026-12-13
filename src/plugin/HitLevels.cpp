#include "HitLevels.h"

#include "ParamSpec.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace syd
{
double HitLevels::time(int k) { return kStart * std::pow(kEnd / kStart, double(k) / double(kPoints)); }

bool renderHitLevels(const ChannelParams& sound, int velocity, HitLevels& out, const std::function<bool()>& abort)
{
    out.tone.assign(HitLevels::kPoints, 0.0);
    out.noise.assign(HitLevels::kPoints, 0.0);
    out.toneFilled.assign(HitLevels::kPoints, false);
    out.noiseFilled.assign(HitLevels::kPoints, false);
    out.seconds = 0;

    auto engine = std::make_unique<Engine>(false);
    engine->setParam(0, Param::ToneWave, sound[Param::ToneWave]);
    engine->finishWaveSwitches();
    for (int i = 0; i < kNumStoredParams; ++i)
        engine->setParam(0, Param(i), sound.v[size_t(i)]);
    engine->setVelocityCurve(0, 0);
    engine->noteOn(0, std::clamp(velocity, 1, 127));

    // the frame where each point's span ends
    std::vector<int64_t> ends(HitLevels::kPoints);
    for (int k = 0; k < HitLevels::kPoints; ++k)
        ends[size_t(k)] = int64_t(std::ceil(HitLevels::time(k + 1) * kFs));
    const int64_t total = ends.back();

    // the noise attack (AD mode) has to be over before silence can end the render
    const bool adMode = sound[Param::NoiseAtkMode] == 0;
    const double attack = adMode ? host::noiseAttackSeconds(sound[Param::NoiseAttack]) : 0.0;
    const int64_t earliestStop = int64_t((std::max(0.05, attack + 0.05)) * kFs);
    const int64_t quietFrames = int64_t(0.15 * kFs);
    constexpr double kQuiet = 3.1623e-4; // -70 dB

    FrameOutput frame {};
    double tonePeak = 0, noisePeak = 0;
    int64_t quietSince = 0;
    int k = 0;
    // the cycle in progress: its largest absolute value and where it was
    double cycleMax = 0, previous = 0;
    int64_t cycleStart = 0, cycleMaxAt = 0;
    const int64_t longestCycle = int64_t(0.03 * kFs);
    auto endCycle = [&](int64_t n)
    {
        if (cycleMax > 0.0)
        {
            int p = k; // the crest lies at or before the frame in progress
            while (p > 0 && cycleMaxAt < ends[size_t(p - 1)])
                --p;
            out.tone[size_t(p)] = std::max(out.tone[size_t(p)], cycleMax);
            out.toneFilled[size_t(p)] = true;
        }
        cycleMax = 0;
        cycleStart = n;
    };
    for (int64_t n = 0; n < total; ++n)
    {
        if ((n & 4095) == 0 && abort && abort())
            return false;
        engine->renderFrame(frame);
        const double value = double(engine->tone(0).lastOutput());
        const double tone = std::abs(value);
        const auto& nc = engine->noise(0);
        const double env = std::abs(std::ldexp(double(nc.mantissa()) / 32768.0, -int(nc.shift())));
        while (k < HitLevels::kPoints - 1 && n >= ends[size_t(k)])
            ++k;
        if ((previous < 0.0 && value >= 0.0) || n - cycleStart >= longestCycle)
            endCycle(n);
        if (tone > cycleMax)
        {
            cycleMax = tone;
            cycleMaxAt = n;
        }
        previous = value;
        if (tone > 0.0)
            out.toneEnd = double(n + 1) / kFs;
        if (env > 0.0)
            out.noiseEnd = double(n + 1) / kFs;
        out.noise[size_t(k)] = std::max(out.noise[size_t(k)], env);
        out.noiseFilled[size_t(k)] = true;
        tonePeak = std::max(tonePeak, tone);
        noisePeak = std::max(noisePeak, env);
        if (tone > tonePeak * kQuiet || env > noisePeak * kQuiet)
            quietSince = n + 1;
        else if (n >= earliestStop && n - quietSince >= quietFrames)
        {
            endCycle(n);
            out.seconds = double(n) / kFs;
            return true;
        }
    }
    endCycle(total);
    out.seconds = double(total) / kFs;
    return true;
}
} // namespace syd
