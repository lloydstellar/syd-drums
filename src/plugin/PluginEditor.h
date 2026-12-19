#pragma once

#include "PluginProcessor.h"
#include "ui/Browser.h"
#include "ui/Pages.h"
#include "ui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace lloydstellar
{
class UpdateCheck;
}

// The plugin window in the Club flyer look (decision 18): the KIT page and one page per
// channel, drawn at 1440 x 900 and scaled as a whole (resizable with a fixed aspect ratio, the
// size remembered per user). Syd Drums Single shows its one channel page.
class PluginEditor final : public juce::AudioProcessorEditor,
                           public juce::FileDragAndDropTarget,
                           private juce::Timer,
                           private ui::theme::Listener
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

    // 0 = KIT, 1..6 = channel page (Syd Drums Single: always its channel page)
    void showPage(int page);
    int page() const { return page_; }

    // The preset browser (ui/Browser.h) over the page: tab 0 = KITS, 1 = SOUNDS; ch: the channel
    // SOUNDS loads into.
    void openBrowser(int tab, int ch);
    void closeBrowser();
    bool browserOpen() const;

    // RANDOM KIT (decision 12): a new sound on every channel, one undo step; the kit is then
    // called "RANDOM KIT". Public for the tools.
    void randomKit();

    // For the snapshot tool: lit hit lights and meters, and optionally a hovered control with
    // its tooltip. browserEntry >= 0: the browser's cursor on that entry.
    void snapshotDemo(bool hover, int browserEntry = -1, const juce::String& hoverId = {});

    // Switches the colour theme (decision 21) of every open editor of this plugin; persist
    // remembers it for the user in Interface.settings (the tools don't).
    void selectTheme(ui::theme::Id id, bool persist);

private:
    class Content;

    void timerCallback() override;
    void themeChanged() override;
    void readSharedSettings(); // the theme another instance or the other plugin chose
    void showMainMenu(juce::Component* target);
    void showChannelMenu(int ch, juce::Component* target);
    void toggleBrowser();
    void stepPreset(int delta);
    void loadBankKit(int bank, int index);
    void loadSound(const Sound& sound, int ch, int builtInIndex);
    juce::String presetName() const;
    juce::String presetPosition() const;
    bool presetChanged() const;
    void chooseImportFile();
    void saveToUserBank();
    void saveSound(); // Syd Drums Single
#if SYD_SINGLE
    Sound userSound(int slot) const; // a USER sound as the browser and the arrows load it
#endif
    void randomChannel(int ch);
    void copyChannel(int ch);
    void pasteChannel(int ch);
    void renameChannel(int ch); // opens the name entry on the KIT column or channel page
    void startUpdateCheck();
    void popup(juce::PopupMenu& menu, juce::Component* target, std::function<void(int)> callback = {});

    PluginProcessor& proc_;
    ui::LookAndFeel lnf_;
    ui::Context ctx_;
    ui::Actions actions_;
    std::unique_ptr<ui::HitAnalyser> analyser_; // before content_: the drawings use it
    std::unique_ptr<Content> content_;
    std::unique_ptr<juce::TooltipWindow> tooltip_;
    int page_ = 0;
    bool presetDrag_ = false;
    juce::Random random_;

    std::unique_ptr<juce::PropertiesFile> settings_;
    int width_ = 0;                 // written to settings_ when the editor closes
    juce::Time settingsTime_;       // modification time of Interface.settings when last read
    int settingsPoll_ = 0;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Component::SafePointer<juce::AlertWindow> saveWindow_;
    juce::String updateVersion_;
    std::unique_ptr<lloydstellar::UpdateCheck> updates_; // last: its callback uses the members above

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};
