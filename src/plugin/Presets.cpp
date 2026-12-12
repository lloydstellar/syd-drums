#include "Presets.h"

#include "BinaryData.h"

#include <algorithm>

namespace
{
void addCategory(std::vector<juce::String>& list, const juce::String& c)
{
    if (std::find(list.begin(), list.end(), c) == list.end())
        list.push_back(c);
}

struct BuiltIn
{
    std::vector<KitBank> banks;
    std::vector<ChannelPreset> channels;

    BuiltIn()
    {
        std::vector<std::pair<int, KitBank>> found;
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        {
            int size = 0;
            const char* data = BinaryData::getNamedResource(BinaryData::namedResourceList[i], size);
            if (data == nullptr)
                continue;
            const auto json = juce::JSON::parse(juce::String::fromUTF8(data, size));
            const auto format = json["format"].toString();
            if (const auto* kits = json["kits"].getArray(); format == "Syd Drums kit bank" && kits != nullptr)
            {
                KitBank bank;
                bank.name = json["bank"].toString();
                for (const auto& v : *kits)
                    if (auto kit = Kit::fromVar(v))
                    {
                        const auto category = v["category"].toString();
                        addCategory(bank.categories, category);
                        bank.kits.push_back({ *kit, category });
                    }
                found.emplace_back(int(json["order"]), std::move(bank));
            }
            else if (const auto* items = json["presets"].getArray(); format == "Syd Drums channel presets" && items != nullptr)
            {
                for (const auto& v : *items)
                {
                    ChannelPreset p;
                    p.name = v["name"].toString();
                    p.category = v["category"].toString();
                    Kit::channelFromVar(v["channel"], p.params, p.velocityCurve, p.channelName);
                    channels.push_back(p);
                }
            }
        }
        std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (auto& f : found)
            banks.push_back(std::move(f.second));
    }
};

const BuiltIn& builtIn()
{
    static const BuiltIn b;
    return b;
}
} // namespace

namespace presets
{
const std::vector<KitBank>& kitBanks() { return builtIn().banks; }

const std::vector<ChannelPreset>& channelPresets() { return builtIn().channels; }

std::vector<juce::String> channelCategories()
{
    std::vector<juce::String> list;
    for (const auto& p : channelPresets())
        addCategory(list, p.category);
    return list;
}
} // namespace presets
