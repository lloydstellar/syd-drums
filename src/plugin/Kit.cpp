#include "Kit.h"

#include "ParamSpec.h"

namespace
{
constexpr int kNumVelocityCurves = 6;

bool isKitParam(syd::Param p) { return p != syd::Param::EchoBpm; }
} // namespace

Kit::MasterFx Kit::masterFxOff()
{
    MasterFx fx {};
    for (size_t i = 0; i < fx.size(); ++i)
        fx[i] = syd::host::masterParams()[i].defaultValue;
    return fx;
}

void Kit::masterFxToVar(const MasterFx& fx, juce::DynamicObject& o)
{
    for (size_t i = 0; i < fx.size(); ++i)
    {
        const auto key = syd::host::masterParams()[i].key;
        o.setProperty(juce::Identifier(juce::String(key.data(), key.size())), fx[i]);
    }
}

Kit::MasterFx Kit::masterFxFromVar(const juce::var& v)
{
    auto fx = masterFxOff();
    for (size_t i = 0; i < fx.size(); ++i)
    {
        const auto& def = syd::host::masterParams()[i];
        const juce::Identifier key(juce::String(def.key.data(), def.key.size()));
        if (v.hasProperty(key))
            fx[i] = juce::jlimit(0, def.maxValue, int(v[key]));
    }
    return fx;
}

juce::String Kit::cleanChannelName(const juce::String& name)
{
    juce::String s;
    for (auto c : name)
        if (c >= 0x20 && c != 0x7f)
            s += juce::String::charToString(c);
    return s.trim().substring(0, kMaxChannelName).trimEnd();
}

Kit Kit::fromProgram(const syd::Program& program, const juce::String& name)
{
    Kit kit;
    kit.name = name;
    kit.channels = program.channels;
    kit.velocityCurve.fill(0);
    kit.echoTempo = juce::jlimit(0, syd::paramInfo(syd::Param::EchoBpm).maxValue, program.echoTempo());
    return kit;
}

juce::var Kit::channelToVar(const syd::ChannelParams& params, int velocityCurve, const juce::String& name)
{
    auto* o = new juce::DynamicObject();
    if (const auto n = cleanChannelName(name); n.isNotEmpty())
        o->setProperty("name", n);
    for (const auto& info : syd::paramTable())
        if (isKitParam(info.id))
            o->setProperty(juce::Identifier(juce::String(info.key.data(), info.key.size())), params[info.id]);
    o->setProperty("velocity_curve", velocityCurve);
    return juce::var(o);
}

void Kit::channelFromVar(const juce::var& c, syd::ChannelParams& params, int& velocityCurve, juce::String& name)
{
    params = syd::ChannelParams {};
    name = cleanChannelName(c["name"].toString());
    for (const auto& info : syd::paramTable())
    {
        const juce::Identifier key(juce::String(info.key.data(), info.key.size()));
        if (isKitParam(info.id) && c.hasProperty(key))
            params[info.id] = juce::jlimit(0, info.maxValue, int(c[key]));
    }
    velocityCurve = juce::jlimit(0, kNumVelocityCurves - 1, int(c["velocity_curve"]));
}

juce::var Kit::toVar() const
{
    juce::Array<juce::var> chans;
    for (int ch = 0; ch < syd::kNumChannels; ++ch)
        chans.add(channelToVar(channels[size_t(ch)], velocityCurve[size_t(ch)], channelNames[size_t(ch)]));
    auto* root = new juce::DynamicObject();
    root->setProperty("name", name);
    root->setProperty("echo_tempo", echoTempo);
    masterFxToVar(masterFx, *root);
    root->setProperty("channels", chans);
    return juce::var(root);
}

std::optional<Kit> Kit::fromVar(const juce::var& v)
{
    const auto* chans = v["channels"].getArray();
    if (chans == nullptr || chans->size() != syd::kNumChannels)
        return std::nullopt;
    Kit kit;
    kit.name = v["name"].toString();
    if (kit.name.isEmpty())
        kit.name = kInitName;
    if (v.hasProperty("echo_tempo"))
        kit.echoTempo = juce::jlimit(0, syd::paramInfo(syd::Param::EchoBpm).maxValue, int(v["echo_tempo"]));
    kit.masterFx = masterFxFromVar(v);
    for (int ch = 0; ch < syd::kNumChannels; ++ch)
        channelFromVar((*chans)[ch], kit.channels[size_t(ch)], kit.velocityCurve[size_t(ch)], kit.channelNames[size_t(ch)]);
    return kit;
}

bool Kit::operator==(const Kit& o) const
{
    if (name != o.name || echoTempo != o.echoTempo || masterFx != o.masterFx || velocityCurve != o.velocityCurve || channelNames != o.channelNames)
        return false;
    for (int ch = 0; ch < syd::kNumChannels; ++ch)
        for (const auto& info : syd::paramTable())
            if (isKitParam(info.id) && channels[size_t(ch)][info.id] != o.channels[size_t(ch)][info.id])
                return false;
    return true;
}
