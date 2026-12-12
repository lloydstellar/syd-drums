#include "PluginEditor.h"
#include "Presets.h"

#include <lloydstellar/UpdateCheck.h>

namespace
{
constexpr int kWidth = 900, kHeight = 780;
constexpr int kRowHeight = 26;

juce::String noteName(int note)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String(names[note % 12]) + juce::String(note / 12 - 2) + " (" + juce::String(note) + ")"; // 36 = C1
}

void select(juce::ComboBox& box, int id)
{
    if (box.getSelectedId() != id)
        box.setSelectedId(id, juce::dontSendNotification);
}
} // namespace

// One channel's setup: MIDI note and learn, velocity curve, chromatic mode, output, hit count.
struct PluginEditor::ChannelRow final : juce::Component
{
    ChannelRow(PluginProcessor& p, int channel) : proc(p), ch(channel)
    {
        name.setText("Channel " + juce::String(ch + 1), juce::dontSendNotification);
        addAndMakeVisible(name);

        for (int n = 0; n < 128; ++n)
            note.addItem(noteName(n), n + 1);
        note.onChange = [this] { proc.setSetup(PluginProcessor::kMidiNote, ch, note.getSelectedId() - 1); };
        learn.onClick = [this] { proc.armLearn(proc.learnChannel() == ch ? -1 : ch); };
        learn.setTooltip("The next note that comes in becomes this channel's note");

        curve.addItemList({ "LIN", "LOG 1", "LOG 2", "LOG 3", "OFFSET 1", "OFFSET 2" }, 1);
        curve.onChange = [this] { proc.setSetup(PluginProcessor::kVelocityCurve, ch, curve.getSelectedId() - 1); };

        chromatic.onClick = [this] { proc.setSetup(PluginProcessor::kChromatic, ch, chromatic.getToggleState() ? 1 : 0); };
        for (int c = 1; c <= 16; ++c)
            chromaticChannel.addItem("MIDI ch " + juce::String(c), c);
        chromaticChannel.onChange = [this]
        { proc.setSetup(PluginProcessor::kChromaticChannel, ch, chromaticChannel.getSelectedId()); };

        output.addItemList({ "MAIN", "OUT 1", "OUT 2", "OUT 3", "OUT 4", "OUT 5", "OUT 6" }, 1);
        output.onChange = [this] { proc.setSetup(PluginProcessor::kOutput, ch, output.getSelectedId() - 1); };

        for (juce::Component* c : std::initializer_list<juce::Component*> { &curve, &chromatic, &chromaticChannel, &hits })
            addAndMakeVisible(c);
        if (!PluginProcessor::kSingle)
            for (juce::Component* c : std::initializer_list<juce::Component*> { &note, &learn, &output })
                addAndMakeVisible(c);
        refresh();
    }

    void refresh()
    {
        select(note, proc.setup(PluginProcessor::kMidiNote, ch) + 1);
        select(curve, proc.setup(PluginProcessor::kVelocityCurve, ch) + 1);
        chromatic.setToggleState(proc.setup(PluginProcessor::kChromatic, ch) != 0, juce::dontSendNotification);
        select(chromaticChannel, proc.setup(PluginProcessor::kChromaticChannel, ch));
        select(output, proc.setup(PluginProcessor::kOutput, ch) + 1);
        const bool armed = proc.learnChannel() == ch;
        learn.setButtonText(armed ? "Waiting" : "Learn");
        learn.setToggleState(armed, juce::dontSendNotification);
        hits.setText(juce::String(proc.hitCount(ch)) + " hits", juce::dontSendNotification);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(0, 2);
        name.setBounds(r.removeFromLeft(80));
        if (!PluginProcessor::kSingle)
        {
            note.setBounds(r.removeFromLeft(110));
            r.removeFromLeft(4);
            learn.setBounds(r.removeFromLeft(70));
            r.removeFromLeft(12);
        }
        curve.setBounds(r.removeFromLeft(100));
        r.removeFromLeft(12);
        chromatic.setBounds(r.removeFromLeft(100));
        chromaticChannel.setBounds(r.removeFromLeft(100));
        r.removeFromLeft(12);
        if (!PluginProcessor::kSingle)
        {
            output.setBounds(r.removeFromLeft(90));
            r.removeFromLeft(12);
        }
        hits.setBounds(r.removeFromLeft(90));
    }

    PluginProcessor& proc;
    const int ch;
    juce::Label name, hits;
    juce::ComboBox note, curve, chromaticChannel, output;
    juce::TextButton learn { "Learn" };
    juce::ToggleButton chromatic { "Chromatic" };
};

PluginEditor::PluginEditor(PluginProcessor& p) : AudioProcessorEditor(p), proc_(p), generic_(p)
{
    addAndMakeVisible(menuButton_);
    menuButton_.onClick = [this] { showMenu(); };

    addAndMakeVisible(kitLabel_);
    kitLabel_.setFont(juce::FontOptions(16.0f, juce::Font::bold));

    addChildComponent(updateButton_);
    updateButton_.onClick = [this]
    {
        if (updates_ != nullptr)
            updates_->downloadPage().launchInDefaultBrowser();
    };

    infoLabel_.setText(PluginProcessor::kSingle
                           ? "Placeholder panel. Every note plays the channel; with Chromatic on, the note sets the pitch."
                           : "Placeholder panel. Drop an .nd2p or .nd2_bank file here to import it.",
                       juce::dontSendNotification);
    infoLabel_.setColour(juce::Label::textColourId, juce::Colours::grey);
    addAndMakeVisible(infoLabel_);

    if (!PluginProcessor::kSingle)
    {
        midiChannelLabel_.setText("Note map MIDI channel", juce::dontSendNotification);
        midiChannelLabel_.setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(midiChannelLabel_);
        midiChannel_.addItem("Omni", 1);
        for (int c = 1; c <= 16; ++c)
            midiChannel_.addItem(juce::String(c), c + 1);
        midiChannel_.onChange = [this] { proc_.setMidiChannel(midiChannel_.getSelectedId() - 1); };
        addAndMakeVisible(midiChannel_);
    }

    headerLabel_.setText(PluginProcessor::kSingle ? "Setup" : "Setup (saved with the project, not in kits, except the velocity curve)",
                         juce::dontSendNotification);
    headerLabel_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    addAndMakeVisible(headerLabel_);

    for (int ch = 0; ch < PluginProcessor::kChannels; ++ch)
    {
        rows_.push_back(std::make_unique<ChannelRow>(proc_, ch));
        addAndMakeVisible(*rows_.back());
    }

    addAndMakeVisible(generic_);

    setResizable(true, true);
    setResizeLimits(700, 500, 2000, 2000);
    setSize(kWidth, kHeight);
    refresh();
    startTimerHz(10);
    startUpdateCheck();
}

PluginEditor::~PluginEditor() = default;

// Once a day at most, for all Lloyd Stellar plug-ins together; see
// github.com/lloydstellar/update-check. Not in the tools (no host, no message loop).
void PluginEditor::startUpdateCheck()
{
    updateVersion_ = {};
    updateButton_.setVisible(false);
    updates_ = std::make_unique<lloydstellar::UpdateCheck>("syd-drums", JucePlugin_VersionString);
    if (proc_.wrapperType != juce::AudioProcessor::wrapperType_Undefined)
        updates_->start([this](const juce::String& v)
        {
            updateVersion_ = v;
            updateButton_.setButtonText("UPDATE " + v);
            updateButton_.setVisible(true);
        });
}

void PluginEditor::paint(juce::Graphics& g) { g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId)); }

void PluginEditor::resized()
{
    auto r = getLocalBounds().reduced(8);
    auto top = r.removeFromTop(30);
    menuButton_.setBounds(top.removeFromLeft(80));
    top.removeFromLeft(12);
    updateButton_.setBounds(top.removeFromRight(130));
    kitLabel_.setBounds(top);
    infoLabel_.setBounds(r.removeFromTop(24));
    r.removeFromTop(6);

    auto header = r.removeFromTop(kRowHeight);
    if (!PluginProcessor::kSingle)
    {
        midiChannel_.setBounds(header.removeFromRight(90));
        midiChannelLabel_.setBounds(header.removeFromRight(170));
    }
    headerLabel_.setBounds(header);
    for (auto& row : rows_)
        row->setBounds(r.removeFromTop(kRowHeight));
    r.removeFromTop(8);
    generic_.setBounds(r);
}

void PluginEditor::refresh()
{
    kitLabel_.setText(juce::String(JucePlugin_Name) + "  " + JucePlugin_VersionString + "    Kit: " + proc_.kitName(),
                      juce::dontSendNotification);
    if (!PluginProcessor::kSingle)
        select(midiChannel_, proc_.midiChannel() + 1);
    for (auto& row : rows_)
        row->refresh();
}

void PluginEditor::timerCallback() { refresh(); }

void PluginEditor::showMenu()
{
    juce::PopupMenu menu;
    menu.addItem("Init kit", [this] { proc_.loadKit(Kit {}); });

    // channel presets: per channel (Syd Drums) or for the one channel (Single), by category
    auto channelMenu = [this](int ch)
    {
        juce::PopupMenu m;
        const auto& list = presets::channelPresets();
        for (const auto& category : presets::channelCategories())
        {
            juce::PopupMenu sub;
            for (size_t i = 0; i < list.size(); ++i)
                if (list[i].category == category)
                    sub.addItem(list[i].name, [this, ch, i]
                    {
                        const auto& p = presets::channelPresets()[i];
                        proc_.loadChannel(ch, p.params, p.velocityCurve);
                    });
            m.addSubMenu(category, sub);
        }
        return m;
    };
#if !SYD_SINGLE
    for (size_t b = 0; b < presets::kitBanks().size(); ++b)
    {
        const auto& bank = presets::kitBanks()[b];
        juce::PopupMenu bankMenu;
        for (const auto& category : bank.categories)
        {
            juce::PopupMenu sub;
            for (size_t i = 0; i < bank.kits.size(); ++i)
                if (bank.kits[i].category == category)
                    sub.addItem(juce::String(int(i) + 1).paddedLeft('0', 3) + "  " + bank.kits[i].kit.name,
                                [this, b, i] { proc_.loadKit(presets::kitBanks()[b].kits[i].kit); });
            bankMenu.addSubMenu(category, sub);
        }
        menu.addSubMenu("Load from " + bank.name + " bank", bankMenu);
    }
    juce::PopupMenu load;
    for (int slot = 0; slot < UserBank::kSlots; ++slot)
        if (!proc_.userBank.isInit(slot))
            load.addItem(juce::String(slot + 1).paddedLeft('0', 3) + "  " + proc_.userBank.name(slot),
                         [this, slot] { proc_.loadKit(proc_.userBank.kit(slot)); });
    menu.addSubMenu("Load from USER bank", load, load.getNumItems() > 0);
    menu.addItem("Save to USER bank...", proc_.userBank.firstInit() >= 0, false, [this] { saveToUserBank(); });
    juce::PopupMenu channels;
    for (int ch = 0; ch < syd::kNumChannels; ++ch)
        channels.addSubMenu("Channel " + juce::String(ch + 1), channelMenu(ch));
    menu.addSubMenu("Load channel preset", channels, !presets::channelPresets().empty());
    menu.addItem("Import .nd2p or .nd2_bank...", [this] { chooseImportFile(); });
#else
    menu.addSubMenu("Load channel preset", channelMenu(0), !presets::channelPresets().empty());
#endif
    menu.addSeparator();
    menu.addSectionHeader(juce::String(JucePlugin_Name) + " " + JucePlugin_VersionString);
    if (updateVersion_.isNotEmpty())
        menu.addItem("Download version " + updateVersion_, [this] { updates_->downloadPage().launchInDefaultBrowser(); });
    menu.addItem("Check for updates", true, lloydstellar::UpdateCheck::isEnabled(), [this]
    {
        lloydstellar::UpdateCheck::setEnabled(!lloydstellar::UpdateCheck::isEnabled());
        startUpdateCheck();
    });
    menu.addItem("Open lloydstellar.nl", [] { juce::URL("https://lloydstellar.nl/syd-drums.html").launchInDefaultBrowser(); });
    // the menu closes when the editor goes, so its items can use this
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&menuButton_));
}

bool PluginEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    if (PluginProcessor::kSingle)
        return false;
    for (const auto& f : files)
        if (juce::File(f).hasFileExtension("nd2p;nd2_bank"))
            return true;
    return false;
}

void PluginEditor::filesDropped(const juce::StringArray& files, int, int)
{
    for (const auto& f : files)
        if (juce::File(f).hasFileExtension("nd2p;nd2_bank"))
        {
            importFile(juce::File(f));
            return;
        }
}

void PluginEditor::chooseImportFile()
{
    chooser_ = std::make_unique<juce::FileChooser>("Import a program or bank", juce::File(), "*.nd2p;*.nd2_bank");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = SafePointer<PluginEditor>(this)](const juce::FileChooser& fc)
                          {
                              if (safe != nullptr && fc.getResult().existsAsFile())
                                  safe->importFile(fc.getResult());
                          });
}

void PluginEditor::importFile(const juce::File& file)
{
#if !SYD_SINGLE
    // Loads the program, after asking when the file has a wrong CRC or clamped values.
    auto loadProgram = [safe = SafePointer<PluginEditor>(this)](const syd::ProgramResult& r, const juce::String& name)
    {
        if (safe == nullptr)
            return;
        const auto kit = Kit::fromProgram(r.program, UserBank::cleanName(name));
        if (r.warnings.empty())
        {
            safe->proc_.loadKit(kit);
            return;
        }
        juce::StringArray lines;
        for (const auto& w : r.warnings)
            lines.add(w);
        juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                         .withIconType(juce::MessageBoxIconType::WarningIcon)
                                         .withTitle("Import " + name)
                                         .withMessage(lines.joinIntoString("\n") + "\n\nLoad it anyway?")
                                         .withButton("Load", 1)
                                         .withButton("Cancel", 0)
                                         .withAssociatedComponent(safe.getComponent()),
                                     [safe, kit](int result)
                                     {
                                         if (safe != nullptr && result == 1)
                                             safe->proc_.loadKit(kit);
                                     });
    };
    auto showError = [this](const juce::String& message)
    {
        juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                         .withIconType(juce::MessageBoxIconType::WarningIcon)
                                         .withTitle("Import")
                                         .withMessage(message)
                                         .withButton("OK", 1)
                                         .withAssociatedComponent(this),
                                     nullptr);
    };

    const auto path = file.getFullPathName().toStdString();
    const auto base = file.getFileNameWithoutExtension();
    if (file.hasFileExtension("nd2p"))
    {
        const auto r = syd::readNd2pFile(path);
        if (!r.ok)
            showError(file.getFileName() + " is not a program file: " + juce::String(r.error));
        else
            loadProgram(r, base);
        return;
    }

    auto bank = std::make_shared<syd::BankResult>(syd::readBankFile(path));
    if (!bank->ok)
    {
        showError(file.getFileName() + " is not a bank file: " + juce::String(bank->error));
        return;
    }
    juce::PopupMenu menu;
    menu.addSectionHeader(file.getFileName());
    for (int i = 0; i < 50; ++i)
        if (bank->present[size_t(i)])
            menu.addItem(i + 1, "Program " + juce::String(i + 1).paddedLeft('0', 2));
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&menuButton_),
                       [bank, base, loadProgram](int result)
                       {
                           if (result > 0)
                               loadProgram(bank->programs[size_t(result - 1)], base + " " + juce::String(result).paddedLeft('0', 2));
                       });
#else
    juce::ignoreUnused(file);
#endif
}

void PluginEditor::saveToUserBank()
{
#if !SYD_SINGLE
    const int slot = proc_.userBank.firstInit();
    if (slot < 0)
        return;
    auto* window = new juce::AlertWindow("Save kit", "Name for USER slot " + juce::String(slot + 1), juce::MessageBoxIconType::NoIcon, this);
    const auto current = proc_.kitName();
    window->addTextEditor("name", current == Kit::kInitName ? "KIT " + juce::String(slot + 1) : current);
    window->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    window->enterModalState(true,
                            juce::ModalCallbackFunction::create([safe = SafePointer<PluginEditor>(this), window, slot](int result)
                            {
                                if (safe == nullptr || result != 1)
                                    return;
                                auto kit = safe->proc_.currentKit();
                                kit.name = UserBank::cleanName(window->getTextEditorContents("name"));
                                safe->proc_.userBank.store(slot, kit);
                                safe->proc_.loadKit(safe->proc_.userBank.kit(slot)); // the stored name
                            }),
                            true);
#endif
}
