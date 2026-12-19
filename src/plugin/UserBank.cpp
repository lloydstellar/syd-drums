#include "UserBank.h"

#include <memory>

UserBank::UserBank() { reload(); }

juce::File UserBank::file()
{
    const auto testDir = juce::SystemStats::getEnvironmentVariable(kTestDataDirVariable, {});
    if (testDir.isNotEmpty() && juce::File::isAbsolutePath(testDir))
        return juce::File(testDir).getChildFile("User Bank.json");

    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    dir = dir.getChildFile("Application Support"); // JUCE gives ~/Library on macOS
#endif
    return dir.getChildFile("Lloyd Stellar").getChildFile("Syd Drums").getChildFile("User Bank.json");
}

juce::String UserBank::cleanName(const juce::String& name)
{
    auto s = name.trim().toUpperCase().retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_.#/+&()!");
    return s.isEmpty() ? Kit::kInitName : s.substring(0, 24);
}

juce::String UserBank::name(int slot) const
{
    const juce::ScopedLock sl(lock_);
    return kits_[size_t(juce::jlimit(0, kSlots - 1, slot))].name;
}

Kit UserBank::kit(int slot) const
{
    const juce::ScopedLock sl(lock_);
    return kits_[size_t(juce::jlimit(0, kSlots - 1, slot))];
}

bool UserBank::isInit(int slot) const { return name(slot) == Kit::kInitName; }

int UserBank::firstInit() const
{
    for (int i = 0; i < kSlots; ++i)
        if (isInit(i))
            return i;
    return -1;
}

void UserBank::reload()
{
    // on the heap: 100 kits are about 90 KB, too much for the stack of a host's thread
    auto kits = std::make_unique<std::array<Kit, kSlots>>();
    const auto json = juce::JSON::parse(file());
    if (const auto* slots = json["slots"].getArray())
        for (int i = 0; i < juce::jmin(kSlots, slots->size()); ++i)
            if (auto k = Kit::fromVar((*slots)[i]))
            {
                k->name = cleanName(k->name);
                (*kits)[size_t(i)] = *k;
            }
    const juce::ScopedLock sl(lock_);
    kits_ = *kits;
}

void UserBank::save()
{
    juce::Array<juce::var> slots;
    {
        const juce::ScopedLock sl(lock_);
        for (const auto& k : kits_)
            slots.add(k.toVar());
    }
    auto* root = new juce::DynamicObject();
    root->setProperty("format", "Syd Drums user bank");
    root->setProperty("version", 1);
    root->setProperty("slots", slots);
    const auto f = file();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(juce::JSON::toString(juce::var(root)));
}

void UserBank::store(int slot, const Kit& kit)
{
    if (slot < 0 || slot >= kSlots)
        return;
    reload();
    {
        const juce::ScopedLock sl(lock_);
        kits_[size_t(slot)] = kit;
        kits_[size_t(slot)].name = cleanName(kit.name);
    }
    save();
}

void UserBank::clear(int slot)
{
    if (slot < 0 || slot >= kSlots)
        return;
    reload();
    {
        const juce::ScopedLock sl(lock_);
        kits_[size_t(slot)] = Kit {};
    }
    save();
}

//==============================================================================
UserSounds::UserSounds() { reload(); }

juce::File UserSounds::file() { return UserBank::file().getSiblingFile("User Sounds.json"); }

juce::String UserSounds::name(int slot) const
{
    const juce::ScopedLock sl(lock_);
    return sounds_[size_t(juce::jlimit(0, kSlots - 1, slot))].name;
}

UserSounds::Entry UserSounds::sound(int slot) const
{
    const juce::ScopedLock sl(lock_);
    return sounds_[size_t(juce::jlimit(0, kSlots - 1, slot))];
}

bool UserSounds::isInit(int slot) const { return name(slot) == Kit::kInitName; }

int UserSounds::firstInit() const
{
    for (int i = 0; i < kSlots; ++i)
        if (isInit(i))
            return i;
    return -1;
}

void UserSounds::reload()
{
    auto sounds = std::make_unique<std::array<Entry, kSlots>>();
    const auto json = juce::JSON::parse(file());
    if (const auto* slots = json["slots"].getArray())
        for (int i = 0; i < juce::jmin(kSlots, slots->size()); ++i)
        {
            const auto& v = (*slots)[i];
            auto& e = (*sounds)[size_t(i)];
            e.name = UserBank::cleanName(v["name"].toString());
            if (e.name == Kit::kInitName)
                continue;
            Kit::channelFromVar(v["channel"], e.params, e.velocityCurve, e.channelName);
            e.masterFx = Kit::masterFxFromVar(v);
        }
    const juce::ScopedLock sl(lock_);
    sounds_ = *sounds;
}

void UserSounds::save()
{
    juce::Array<juce::var> slots;
    {
        const juce::ScopedLock sl(lock_);
        for (const auto& e : sounds_)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty("name", e.name);
            if (e.name != Kit::kInitName)
            {
                o->setProperty("channel", Kit::channelToVar(e.params, e.velocityCurve, e.channelName));
                Kit::masterFxToVar(e.masterFx, *o);
            }
            slots.add(juce::var(o));
        }
    }
    auto* root = new juce::DynamicObject();
    root->setProperty("format", "Syd Drums user sounds");
    root->setProperty("version", 1);
    root->setProperty("slots", slots);
    const auto f = file();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(juce::JSON::toString(juce::var(root)));
}

void UserSounds::store(int slot, const Entry& sound)
{
    if (slot < 0 || slot >= kSlots)
        return;
    reload();
    {
        const juce::ScopedLock sl(lock_);
        auto& e = sounds_[size_t(slot)];
        e = sound;
        e.name = UserBank::cleanName(sound.name);
        e.channelName = Kit::cleanChannelName(sound.channelName);
    }
    save();
}
