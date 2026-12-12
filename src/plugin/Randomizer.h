// The randomizer (decision 12): a new sound for one channel, put together from real factory
// sounds so the result stays usable. Each section of the channel (tone, mix, noise, click,
// distortion, EQ, echo) comes whole from a randomly picked channel of the FACTORY bank, so the
// values inside a section belong together. Level, Pan and Mute Group stay as they are: the
// balance of the kit is the player's.
#pragma once

#include "Params.h"

#include <juce_core/juce_core.h>

namespace randomizer
{
syd::ChannelParams channel(const syd::ChannelParams& current, juce::Random& random);
} // namespace randomizer
