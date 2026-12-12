#pragma once

#include "PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace lloydstellar
{
class UpdateCheck;
}

// Placeholder editor for PLAN phase 4: a menu bar, the setup that is not a host parameter, and
// JUCE's generic parameter list. It is a test panel, not a design; the real interface is phase 5.
class PluginEditor final : public juce::AudioProcessorEditor,
                           public juce::FileDragAndDropTarget,
                           private juce::Timer
{
public:
    explicit PluginEditor(PluginProcessor&);
    ~PluginEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    // Kit import (.nd2p and .nd2_bank), also used by the tools.
    void importFile(const juce::File& file);

private:
    struct ChannelRow;

    void timerCallback() override;
    void showMenu();
    void chooseImportFile();
    void saveToUserBank();
    void startUpdateCheck();
    void refresh();

    PluginProcessor& proc_;

    juce::TextButton menuButton_ { "Menu" };
    juce::TextButton updateButton_;
    juce::Label kitLabel_, infoLabel_;
    juce::Label midiChannelLabel_;
    juce::ComboBox midiChannel_;
    juce::Label headerLabel_;
    std::vector<std::unique_ptr<ChannelRow>> rows_;
    juce::GenericAudioProcessorEditor generic_;

    std::unique_ptr<juce::FileChooser> chooser_;
    juce::String updateVersion_;
    std::unique_ptr<lloydstellar::UpdateCheck> updates_; // last: its callback uses the members above

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};
