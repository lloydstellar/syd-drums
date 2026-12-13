#include "Presets.h"

#include "BinaryData.h"

#include <algorithm>
#include <map>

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
    std::vector<Sound> sounds;
    std::vector<juce::String> roles;

    BuiltIn()
    {
        std::vector<std::pair<int, KitBank>> found;
        juce::var library;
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
            else if (format == "Syd Drums sound library")
                library = json;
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
        readLibrary(library);
    }

    void readLibrary(const juce::var& json)
    {
        if (const auto* r = json["roles"].getArray())
            for (const auto& v : *r)
                roles.push_back(v.toString());
        const auto* items = json["sounds"].getArray();
        if (items == nullptr)
            return;
        std::map<juce::String, int> presetIndex;
        for (size_t i = 0; i < channels.size(); ++i)
            presetIndex.emplace(channels[i].name, int(i));
        std::map<std::pair<juce::String, juce::String>, const Kit*> kits;
        for (const auto& b : banks)
            for (const auto& e : b.kits)
                kits.emplace(std::make_pair(b.name, e.kit.name), &e.kit);
        for (const auto& item : *items)
        {
            const auto* from = item["from"].getArray();
            if (from == nullptr)
                continue;
            for (const auto& ref : *from)
            {
                Sound s;
                s.role = item["role"].toString();
                if (ref.hasProperty("preset"))
                {
                    const auto it = presetIndex.find(ref["preset"].toString());
                    if (it == presetIndex.end())
                        continue;
                    const auto& p = channels[size_t(it->second)];
                    s.title = p.name;
                    s.channelName = p.channelName;
                    s.params = p.params;
                    s.velocityCurve = p.velocityCurve;
                    s.preset = it->second;
                }
                else
                {
                    const auto it = kits.find({ ref["bank"].toString(), ref["kit"].toString() });
                    const int ch = int(ref["channel"]) - 1;
                    if (it == kits.end() || ch < 0 || ch >= syd::kNumChannels)
                        continue;
                    const Kit& k = *it->second;
                    s.title = k.channelNames[size_t(ch)];
                    s.kit = k.name;
                    s.bank = it->first.first;
                    s.channelName = s.title;
                    s.params = k.channels[size_t(ch)];
                    s.velocityCurve = k.velocityCurve[size_t(ch)];
                }
                sounds.push_back(s);
                break;
            }
        }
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

const std::vector<Sound>& sounds() { return builtIn().sounds; }

const std::vector<juce::String>& soundRoles() { return builtIn().roles; }

juce::String roleOfName(const juce::String& channelName)
{
    auto words = juce::StringArray::fromTokens(channelName.toUpperCase().trim(), " ", "");
    words.removeEmptyStrings();
    if (words.isEmpty())
        return {};
    juce::String role = words[0];
    if (role == "HAT" || role == "HATS" || role == "HH")
        role = "HAT";
    else if (role == "BD")
        role = "KICK";
    else if (role == "SD")
        role = "SNARE";
    else if (role == "CY" || role == "CRASH" || role == "RIDE")
        role = "CYMBAL";
    const auto& roles = soundRoles();
    auto known = [&roles](const juce::String& r) { return std::find(roles.begin(), roles.end(), r) != roles.end(); };
    if (!known(role) && role.endsWith("S") && known(role.dropLastCharacters(1)))
        role = role.dropLastCharacters(1);
    return known(role) ? role : juce::String();
}

std::vector<juce::String> channelCategories()
{
    std::vector<juce::String> list;
    for (const auto& p : channelPresets())
        addCategory(list, p.category);
    return list;
}
} // namespace presets

juce::String Sound::name() const
{
    return kit.isEmpty() ? title : title + " " + juce::String(juce::CharPointer_UTF8("\xc2\xb7")) + " " + kit;
}
