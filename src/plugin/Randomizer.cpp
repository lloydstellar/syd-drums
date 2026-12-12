#include "Randomizer.h"

#include "Presets.h"

#include <vector>

namespace randomizer
{
namespace
{
using P = syd::Param;

// The channel sounds of the FACTORY bank (all built-in kit banks if it is missing).
const std::vector<const syd::ChannelParams*>& pool()
{
    static const std::vector<const syd::ChannelParams*> sounds = []
    {
        std::vector<const syd::ChannelParams*> v;
        for (int pass = 0; pass < 2 && v.empty(); ++pass)
            for (const auto& bank : presets::kitBanks())
                if (pass == 1 || bank.name == "FACTORY")
                    for (const auto& e : bank.kits)
                        for (const auto& ch : e.kit.channels)
                            v.push_back(&ch);
        return v;
    }();
    return sounds;
}

const std::vector<std::vector<P>>& sections()
{
    static const std::vector<std::vector<P>> s {
        { P::ToneWave, P::ToneSpectra, P::ToneTimbre, P::ToneTimbEnv, P::ToneTimbDec, P::TonePunch, P::ToneDecayType,
          P::ToneDecay, P::ToneDecLo, P::TonePitch, P::ToneBend, P::ToneBendTime },
        { P::Mix },
        { P::NoiseFilterType, P::NoiseFilterFreq, P::NoiseFilterRes, P::NoiseFilterEnv, P::NoiseAtkMode, P::NoiseAttack,
          P::NoiseDecayType, P::NoiseDecay, P::NoiseDecLo },
        { P::ClickLevel, P::ClickType },
        { P::DistAmount, P::DistType },
        { P::EqFreq, P::EqGain },
        { P::EchoFeedback, P::EchoAmount },
    };
    return s;
}
} // namespace

syd::ChannelParams channel(const syd::ChannelParams& current, juce::Random& random)
{
    auto result = current;
    const auto& sounds = pool();
    if (sounds.empty())
        return result;
    for (const auto& section : sections())
    {
        const auto& from = *sounds[size_t(random.nextInt(int(sounds.size())))];
        for (const P p : section)
            result[p] = from[p];
    }
    return result;
}
} // namespace randomizer
