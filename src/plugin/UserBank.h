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

    static juce::File file();
    static juce::String cleanName(const juce::String& name);

private:
    void save();

    mutable juce::CriticalSection lock_;
    std::array<Kit, kSlots> kits_ {};
};
