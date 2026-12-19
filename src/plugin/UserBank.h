// The USER bank (decision 11): kits the player stores, as JSON in
// "Lloyd Stellar/Syd Drums/User Bank.json" in the user's application data folder, shared by every
// instance and project. Empty slots are called INIT. Changes happen on the message thread.
#pragma once

#include "Kit.h"

#include <juce_core/juce_core.h>

#include <array>

class UserBank
{
public:
    static constexpr int kSlots = 100;

    UserBank();

    juce::String name(int slot) const;
    Kit kit(int slot) const;
    bool isInit(int slot) const;
    int firstInit() const; // -1 when the bank is full

    // Each change reloads the file first, so two instances don't overwrite each other's work.
    void store(int slot, const Kit& kit);
    void clear(int slot);
    void reload();

    // "Lloyd Stellar/Syd Drums/User Bank.json" in the user's application data folder. Interface.settings
    // sits next to it. Only for the test tools: when the environment variable kTestDataDirVariable
    // holds an absolute path, the file is in that folder instead, so a test never touches the
    // user's own files (HOME doesn't move the data folder on macOS or Windows).
    static juce::File file();
    static constexpr const char* kTestDataDirVariable = "SYD_DRUMS_TEST_DATA_DIR";
    static juce::String cleanName(const juce::String& name);

private:
    void save();

    mutable juce::CriticalSection lock_;
    std::array<Kit, kSlots> kits_ {};
};

// The USER sounds of Syd Drums Single (decision 24): sounds the player stores with SAVE SOUND,
// each with its channel name and master effects, as JSON in "User Sounds.json" next to the USER
// bank. Empty slots are called INIT. Changes happen on the message thread.
class UserSounds
{
public:
    static constexpr int kSlots = 100;

    struct Entry
    {
        juce::String name { Kit::kInitName };
        syd::ChannelParams params {};
        int velocityCurve = 0;
        juce::String channelName;
        Kit::MasterFx masterFx = Kit::masterFxOff();
    };

    UserSounds();

    juce::String name(int slot) const;
    Entry sound(int slot) const;
    bool isInit(int slot) const;
    int firstInit() const; // -1 when all slots are taken

    // Each change reloads the file first, as in UserBank.
    void store(int slot, const Entry& sound);
    void reload();

    static juce::File file(); // next to UserBank::file()

private:
    void save();

    mutable juce::CriticalSection lock_;
    std::array<Entry, kSlots> sounds_ {};
};
