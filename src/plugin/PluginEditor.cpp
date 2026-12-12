#include "PluginEditor.h"

#include "Presets.h"
#include "Randomizer.h"
#include "UserBank.h"
#include "ui/UiText.h"

#include <lloydstellar/UpdateCheck.h>

namespace
{
using PP = PluginProcessor;
constexpr int kKitHeaderHeight = 92, kKitHeaderGap = 16, kChannelHeaderHeight = 76;
constexpr int kMinWidth = 960, kMaxWidth = 2880;

int wrap(int v, int n) { return n <= 0 ? 0 : ((v % n) + n) % n; }

// Kits are compared on what a preset stores, the kit name aside: every channel the plugin has,
// velocity curves, channel names, echo tempo. A renamed channel counts as a change.
bool sameKit(const Kit& a, const Kit& b, bool withEchoTempo)
{
    for (int ch = 0; ch < PP::kChannels; ++ch)
    {
        for (const auto& info : syd::paramTable())
            if (info.id != syd::Param::EchoBpm && a.channels[size_t(ch)][info.id] != b.channels[size_t(ch)][info.id])
                return false;
        if (a.velocityCurve[size_t(ch)] != b.velocityCurve[size_t(ch)] || a.channelNames[size_t(ch)] != b.channelNames[size_t(ch)])
            return false;
    }
    return !withEchoTempo || a.echoTempo == b.echoTempo;
}

juce::File settingsFile() { return UserBank::file().getSiblingFile("Interface.settings"); }
} // namespace

//==============================================================================
// Everything at the design size; the editor scales it as a whole.
class PluginEditor::Content final : public juce::Component
{
public:
    Content(ui::Context& ctx, ui::Actions& actions) : strip(ctx, actions), header(ctx, actions)
    {
        addAndMakeVisible(strip);
        addAndMakeVisible(header);
        if (!PP::kSingle)
        {
            kit = std::make_unique<ui::KitPage>(ctx, actions);
            addChildComponent(*kit);
        }
        for (int ch = 0; ch < PP::kChannels; ++ch)
        {
            channels.push_back(std::make_unique<ui::ChannelPage>(ctx, actions, ch));
            addChildComponent(*channels.back());
        }
        addAndMakeVisible(link);
        setComponentID(ui::LookAndFeel::kContentId);
        setSize(ui::kDesignWidth, ui::kDesignHeight);
    }

    void layout(int page)
    {
        const bool kitPage = page == 0 && kit != nullptr;
        header.kitPage = kitPage;
        strip.setBounds(0, 0, ui::kDesignWidth, 44);
        header.setBounds(0, 44, ui::kDesignWidth, kitPage ? kKitHeaderHeight : kChannelHeaderHeight);
        if (kit != nullptr)
        {
            kit->setBounds(0, 44 + kKitHeaderHeight + kKitHeaderGap, ui::kDesignWidth, ui::kDesignHeight - (44 + kKitHeaderHeight + kKitHeaderGap));
            kit->setVisible(kitPage);
        }
        for (size_t i = 0; i < channels.size(); ++i)
        {
            auto& c = *channels[i];
            c.setBounds(0, 44 + kChannelHeaderHeight + 18, ui::kDesignWidth, ui::kDesignHeight - (44 + kChannelHeaderHeight + 18));
            c.setVisible(!kitPage && (PP::kSingle || int(i) == page - 1));
        }
        link.setBounds(ui::kDesignWidth - 28 - 120, ui::kDesignHeight - 14 - 17, 120, 17);
        link.toFront(false);
        header.repaint();
        strip.repaint();
    }

    void paint(juce::Graphics& g) override { g.fillAll(ui::colour::red); }

    ui::StatusStrip strip;
    ui::Header header;
    std::unique_ptr<ui::KitPage> kit;
    std::vector<std::unique_ptr<ui::ChannelPage>> channels;
    ui::LinkText link;
};

//==============================================================================
PluginEditor::PluginEditor(PluginProcessor& p) : AudioProcessorEditor(p), proc_(p), ctx_(p, *this)
{
    setLookAndFeel(&lnf_);
    ctx_.touched(ctx_.param(0, int(syd::Param::TonePitch)), 0, int(syd::Param::TonePitch));

    auto& a = actions_;
    a.page = [this] { return page_; };
    a.selectPage = [this](int pg) { showPage(pg); };
    a.mainMenu = [this](juce::Component* t) { showMainMenu(t); };
    a.presetMenu = [this](juce::Component* t) { showPresetMenu(t); };
    a.stepPreset = [this](int d) { stepPreset(d); };
    a.presetName = [this] { return presetName(); };
    a.presetPosition = [this] { return presetPosition(); };
    a.presetChanged = [this] { return presetChanged(); };
    a.saveKit = [this] { saveToUserBank(); };
    a.randomKit = [this] { randomKit(); };
    a.beginPresetDrag = [this]
    {
        presetDrag_ = true;
        proc_.beginEdit();
    };
    a.endPresetDrag = [this]
    {
        presetDrag_ = false;
        proc_.endEdit();
    };
    a.randomChannel = [this](int ch) { randomChannel(ch); };
    a.copyChannel = [this](int ch) { copyChannel(ch); };
    a.pasteChannel = [this](int ch) { pasteChannel(ch); };
    a.channelPresetMenu = [this](int ch, juce::Component* t) { showChannelPresetMenu(ch, t); };
    a.channelMenu = [this](int ch, juce::Component* t) { showChannelMenu(ch, t); };
    a.updateVersion = [this] { return updateVersion_; };
    a.openUpdate = [this]
    {
        if (updates_ != nullptr)
            updates_->downloadPage().launchInDefaultBrowser();
    };

    content_ = std::make_unique<Content>(ctx_, actions_);
    addAndMakeVisible(*content_);
    tooltip_ = std::make_unique<juce::TooltipWindow>(content_.get(), 600);

    // size: remembered per user, otherwise as large as the screen comfortably allows
    juce::PropertiesFile::Options options;
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    settings_ = std::make_unique<juce::PropertiesFile>(settingsFile(), options);
    int width = ui::kDesignWidth;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        width = juce::jmin(width, int((display->userBounds.getHeight() - 80) * ui::kDesignWidth / ui::kDesignHeight));
    width = settings_->getIntValue(PP::kSingle ? "widthSingle" : "width", width);
    width = juce::jlimit(kMinWidth, kMaxWidth, width);

    setResizable(true, true);
    setResizeLimits(kMinWidth, kMinWidth * ui::kDesignHeight / ui::kDesignWidth, kMaxWidth, kMaxWidth * ui::kDesignHeight / ui::kDesignWidth);
    getConstrainer()->setFixedAspectRatio(double(ui::kDesignWidth) / double(ui::kDesignHeight));
    setSize(width, juce::roundToInt(width * double(ui::kDesignHeight) / ui::kDesignWidth));

    showPage(PP::kSingle ? 1 : proc_.editorPage);
    startTimerHz(30);
    startUpdateCheck();
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    if (presetDrag_)
        proc_.endEdit();
    juce::PopupMenu::dismissAllActiveMenus();
    if (saveWindow_ != nullptr)
    {
        saveWindow_->setLookAndFeel(nullptr);
        saveWindow_->exitModalState(0);
    }
    tooltip_.reset();
    content_.reset();
    setLookAndFeel(nullptr);
}

// Once a day at most, for all Lloyd Stellar plug-ins together; see
// github.com/lloydstellar/update-check. Not in the tools (no host, no message loop).
void PluginEditor::startUpdateCheck()
{
    updateVersion_ = {};
    updates_ = std::make_unique<lloydstellar::UpdateCheck>("syd-drums", JucePlugin_VersionString);
    if (proc_.wrapperType != juce::AudioProcessor::wrapperType_Undefined)
        updates_->start([this](const juce::String& v)
        {
            updateVersion_ = v;
            content_->strip.repaint();
        });
}

void PluginEditor::paint(juce::Graphics& g) { g.fillAll(ui::colour::red); }

void PluginEditor::resized()
{
    content_->setTransform(juce::AffineTransform::scale(float(getWidth()) / float(ui::kDesignWidth)));
    if (proc_.wrapperType != juce::AudioProcessor::wrapperType_Undefined && settings_ != nullptr)
        settings_->setValue(PP::kSingle ? "widthSingle" : "width", getWidth()); // written when the editor closes
}

void PluginEditor::showPage(int pg)
{
    page_ = PP::kSingle ? 1 : juce::jlimit(0, PP::kChannels, pg);
    proc_.editorPage = page_;
    content_->layout(page_);
}

void PluginEditor::timerCallback()
{
    content_->strip.tick();
    content_->header.refresh();
    if (content_->kit != nullptr && content_->kit->isVisible())
        content_->kit->refresh();
    for (auto& c : content_->channels)
        if (c->isVisible())
            c->refresh();
    for (auto* c : ctx_.controls)
        if (c->isShowing())
            c->refresh();
}

void PluginEditor::snapshotDemo(bool hover)
{
    auto& s = content_->strip;
    const float meters[] = { 0.62f, 0.84f, 0.10f, 0.0f, 0.55f, 0.28f };
    for (int ch = 0; ch < PP::kChannels; ++ch)
        s.setDemo(ch, ch == 1 || ch == 4, PP::kSingle ? 0.7f : meters[ch]);
    s.setDemo(-1, false, 0.8f);
    if (!hover)
        return;
    auto visible = [this](juce::Component* c)
    {
        for (; c != nullptr && c != this; c = c->getParentComponent())
            if (!c->isVisible())
                return false;
        return c == this;
    };
    const int want = int(syd::Param::NoiseFilterFreq);
    for (auto* c : ctx_.controls)
        if (visible(c) && c->target() == want)
        {
            c->setHover(true);
            const auto centre = c->getScreenBounds().getCentre();
            ui::LookAndFeel::tooltipAnchor = c;
            tooltip_->displayTip(centre, c->getTooltip());
            ui::LookAndFeel::tooltipAnchor = nullptr;
            ctx_.touched(c->parameter(), c->channel(), c->target());
            break;
        }
}

//==============================================================================
void PluginEditor::popup(juce::PopupMenu& menu, juce::Component* target, std::function<void(int)> callback)
{
    menu.setLookAndFeel(&lnf_);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
                       [cb = std::move(callback)](int r)
                       {
                           if (cb)
                               cb(r);
                       });
}

juce::String PluginEditor::presetName() const
{
    const auto ref = proc_.presetRef();
    if (PP::kSingle && ref.bank == PP::kChannelPresets)
    {
        const auto& list = presets::channelPresets();
        if (ref.index >= 0 && ref.index < int(list.size()))
            return list[size_t(ref.index)].name;
    }
    return proc_.kitName();
}

juce::String PluginEditor::presetPosition() const
{
    const auto ref = proc_.presetRef();
    const auto& banks = presets::kitBanks();
    if (ref.bank >= 0 && ref.bank < int(banks.size()))
        return banks[size_t(ref.bank)].name + " " + ui::kDot + " " + juce::String(ref.index + 1) + " / " + juce::String(int(banks[size_t(ref.bank)].kits.size()));
    if (ref.bank == PP::kUserBank)
        return "USER " + ui::kDot + " " + juce::String(ref.index + 1) + " / " + juce::String(UserBank::kSlots);
    if (ref.bank == PP::kChannelPresets)
    {
        const auto& list = presets::channelPresets();
        if (ref.index < 0 || ref.index >= int(list.size()))
            return {};
        const auto& cat = list[size_t(ref.index)].category;
        int n = 0, pos = 0;
        for (int i = 0; i < int(list.size()); ++i)
            if (list[size_t(i)].category == cat)
            {
                ++n;
                if (i == ref.index)
                    pos = n;
            }
        return cat + " " + ui::kDot + " " + juce::String(pos) + " / " + juce::String(n);
    }
    return {};
}

bool PluginEditor::presetChanged() const
{
    const auto ref = proc_.presetRef();
    const auto now = proc_.currentKit();
    const auto& banks = presets::kitBanks();
    if (ref.bank >= 0 && ref.bank < int(banks.size()) && ref.index >= 0 && ref.index < int(banks[size_t(ref.bank)].kits.size()))
        return !sameKit(now, banks[size_t(ref.bank)].kits[size_t(ref.index)].kit, true);
#if !SYD_SINGLE
    if (ref.bank == PP::kUserBank && ref.index >= 0 && ref.index < UserBank::kSlots)
        return !sameKit(now, proc_.userBank.kit(ref.index), true);
#endif
    if (ref.bank == PP::kChannelPresets && ref.index >= 0 && ref.index < int(presets::channelPresets().size()))
    {
        const auto& p = presets::channelPresets()[size_t(ref.index)];
        Kit k = now;
        k.channels[0] = p.params;
        k.velocityCurve[0] = p.velocityCurve;
        k.channelNames[0] = p.channelName;
        return !sameKit(now, k, false);
    }
    return !sameKit(now, proc_.baselineKit(), true);
}

void PluginEditor::loadBankKit(int bank, int index)
{
    Kit kit;
    if (bank == PP::kUserBank)
    {
#if !SYD_SINGLE
        kit = proc_.userBank.kit(index);
#endif
    }
    else
        kit = presets::kitBanks()[size_t(bank)].kits[size_t(index)].kit;
    proc_.undoable([&] { proc_.loadKit(kit); });
    proc_.setPresetRef({ bank, index });
}

void PluginEditor::loadChannelPreset(int ch, int index)
{
    const auto& p = presets::channelPresets()[size_t(index)];
    proc_.undoable([&] { proc_.loadChannel(ch, p.params, p.velocityCurve, true, p.channelName); });
    if (PP::kSingle)
        proc_.setPresetRef({ PP::kChannelPresets, index });
}

void PluginEditor::stepPreset(int delta)
{
    if (delta == 0)
        return;
    const auto ref = proc_.presetRef();
    if (PP::kSingle)
    {
        const int n = int(presets::channelPresets().size());
        if (n == 0)
            return;
        const int idx = ref.bank == PP::kChannelPresets ? wrap(ref.index + delta, n) : (delta > 0 ? 0 : n - 1);
        loadChannelPreset(0, idx);
        return;
    }
#if !SYD_SINGLE
    const auto& banks = presets::kitBanks();
    if (ref.bank == PP::kUserBank)
    {
        int slot = ref.index;
        for (int step = 0; step < std::abs(delta); ++step)
            for (int k = 1; k <= UserBank::kSlots; ++k)
            {
                const int s = wrap(slot + (delta > 0 ? k : -k), UserBank::kSlots);
                if (!proc_.userBank.isInit(s))
                {
                    slot = s;
                    break;
                }
            }
        if (slot != ref.index && slot >= 0)
            loadBankKit(PP::kUserBank, slot);
        return;
    }
    if (banks.empty())
        return;
    if (ref.bank >= 0 && ref.bank < int(banks.size()))
        loadBankKit(ref.bank, wrap(ref.index + delta, int(banks[size_t(ref.bank)].kits.size())));
    else
        loadBankKit(0, delta > 0 ? 0 : int(banks[0].kits.size()) - 1);
#endif
}

juce::PopupMenu PluginEditor::channelPresetItems(int ch)
{
    juce::PopupMenu m;
    const auto& list = presets::channelPresets();
    const auto ref = proc_.presetRef();
    for (const auto& category : presets::channelCategories())
    {
        juce::PopupMenu sub;
        bool current = false;
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].category == category)
            {
                const bool tick = PP::kSingle && ref.bank == PP::kChannelPresets && ref.index == int(i);
                current = current || tick;
                sub.addItem(list[i].name, true, tick, [this, ch, i] { loadChannelPreset(ch, int(i)); });
            }
        m.addSubMenu(category, sub, true, nullptr, current);
    }
    return m;
}

void PluginEditor::showChannelPresetMenu(int ch, juce::Component* target)
{
    auto m = channelPresetItems(ch);
    popup(m, target);
}

void PluginEditor::showPresetMenu(juce::Component* target)
{
    juce::PopupMenu menu;
    if (PP::kSingle)
    {
        menu = channelPresetItems(0);
        menu.addSeparator();
        menu.addItem("Init sound", [this]
        {
            proc_.undoable([this] { proc_.loadChannel(0, syd::ChannelParams {}, 0, true, juce::String()); });
            proc_.setPresetRef({});
        });
        popup(menu, target);
        return;
    }
#if !SYD_SINGLE
    const auto ref = proc_.presetRef();
    for (size_t b = 0; b < presets::kitBanks().size(); ++b)
    {
        const auto& bank = presets::kitBanks()[b];
        juce::PopupMenu bankMenu;
        for (const auto& category : bank.categories)
        {
            juce::PopupMenu sub;
            bool current = false;
            for (size_t i = 0; i < bank.kits.size(); ++i)
                if (bank.kits[i].category == category)
                {
                    const bool tick = ref.bank == int(b) && ref.index == int(i);
                    current = current || tick;
                    sub.addItem(juce::String(int(i) + 1).paddedLeft('0', 3) + "  " + bank.kits[i].kit.name, true, tick,
                                [this, b, i] { loadBankKit(int(b), int(i)); });
                }
            bankMenu.addSubMenu(category, sub, true, nullptr, current);
        }
        menu.addSubMenu(bank.name, bankMenu, true, nullptr, ref.bank == int(b));
    }
    juce::PopupMenu user;
    for (int slot = 0; slot < UserBank::kSlots; ++slot)
        if (!proc_.userBank.isInit(slot))
            user.addItem(juce::String(slot + 1).paddedLeft('0', 3) + "  " + proc_.userBank.name(slot), true,
                         ref.bank == PP::kUserBank && ref.index == slot, [this, slot] { loadBankKit(PP::kUserBank, slot); });
    if (user.getNumItems() == 0)
        user.addItem("No kits stored yet", false, false, nullptr);
    menu.addSubMenu("USER", user, true, nullptr, ref.bank == PP::kUserBank);
    menu.addSeparator();
    menu.addItem("Save to USER bank...", [this] { saveToUserBank(); });
    menu.addItem("Init kit", [this]
    {
        proc_.undoable([this] { proc_.loadKit(Kit {}); });
        proc_.setPresetRef({});
    });
    menu.addItem("Import .nd2p or .nd2_bank...", [this] { chooseImportFile(); });
    popup(menu, target);
#endif
}

void PluginEditor::showMainMenu(juce::Component* target)
{
    juce::PopupMenu menu;
    if (PP::kSingle)
    {
        menu.addSubMenu("Channel presets", channelPresetItems(0));
        menu.addItem("Init sound", [this]
        {
            proc_.undoable([this] { proc_.loadChannel(0, syd::ChannelParams {}, 0, true, juce::String()); });
            proc_.setPresetRef({});
        });
    }
    else
    {
        menu.addItem("Kit presets...", [this] { showPresetMenu(&content_->header); });
        menu.addItem("Save to USER bank...", [this] { saveToUserBank(); });
        menu.addItem("Init kit", [this]
        {
            proc_.undoable([this] { proc_.loadKit(Kit {}); });
            proc_.setPresetRef({});
        });
        menu.addItem("Import .nd2p or .nd2_bank...", [this] { chooseImportFile(); });
    }
    menu.addSeparator();
    menu.addItem("Undo", proc_.canUndo(), false, [this] { proc_.undo(); });
    menu.addItem("Redo", proc_.canRedo(), false, [this] { proc_.redo(); });
    menu.addSeparator();
    menu.addSectionHeader(juce::String(JucePlugin_Name) + " " + JucePlugin_VersionString);
    if (updateVersion_.isNotEmpty())
        menu.addItem("Download version " + updateVersion_, [this] { updates_->downloadPage().launchInDefaultBrowser(); });
    menu.addItem("Check for updates", true, lloydstellar::UpdateCheck::isEnabled(), [this]
    {
        lloydstellar::UpdateCheck::setEnabled(!lloydstellar::UpdateCheck::isEnabled());
        startUpdateCheck();
    });
    menu.addItem("Open lloydstellar.nl", [] { juce::URL("https://lloydstellar.nl").launchInDefaultBrowser(); });
    popup(menu, target);
}

void PluginEditor::showChannelMenu(int ch, juce::Component* target)
{
    juce::PopupMenu m;
    const auto name = proc_.channelName(ch).toUpperCase();
    m.addSectionHeader("Channel " + juce::String(ch + 1) + (name.isNotEmpty() ? " " + ui::kDot + " " + name : juce::String()));
    if (page_ != ch + 1)
        m.addItem("Show channel " + juce::String(ch + 1), [this, ch] { showPage(ch + 1); });
    m.addItem("Play", [this, ch] { proc_.audition(ch); });
    m.addItem("Rename channel...", [this, ch] { renameChannel(ch); });
    m.addSeparator();
    m.addSubMenu("Channel presets", channelPresetItems(ch));
    m.addItem(PP::kSingle ? "Random sound" : "Random channel", [this, ch] { randomChannel(ch); });
    m.addItem("Copy channel", [this, ch] { copyChannel(ch); });
    m.addItem("Paste channel", [this, ch] { pasteChannel(ch); });
    m.addItem("Init channel", [this, ch]
    { proc_.undoable([this, ch] { proc_.loadChannel(ch, syd::ChannelParams {}, 0, false, juce::String()); }); });
    popup(m, target);
}

void PluginEditor::renameChannel(int ch)
{
    if (page_ == 0 && content_->kit != nullptr)
        content_->kit->startRename(ch);
    else if (ch >= 0 && ch < int(content_->channels.size()))
        content_->channels[size_t(ch)]->startRename();
}

//==============================================================================
void PluginEditor::randomChannel(int ch)
{
    const auto kit = proc_.currentKit();
    const auto sound = randomizer::channel(kit.channels[size_t(ch)], random_);
    proc_.undoable([&] { proc_.loadChannel(ch, sound, kit.velocityCurve[size_t(ch)], false); });
}

void PluginEditor::randomKit()
{
    const auto kit = proc_.currentKit();
    proc_.undoable([&]
    {
        for (int ch = 0; ch < PP::kChannels; ++ch)
            proc_.loadChannel(ch, randomizer::channel(kit.channels[size_t(ch)], random_), kit.velocityCurve[size_t(ch)], false);
    });
}

void PluginEditor::copyChannel(int ch)
{
    const auto kit = proc_.currentKit();
    auto* o = new juce::DynamicObject();
    o->setProperty("format", "Syd Drums channel");
    o->setProperty("channel", Kit::channelToVar(kit.channels[size_t(ch)], kit.velocityCurve[size_t(ch)], kit.channelNames[size_t(ch)]));
    juce::SystemClipboard::copyTextToClipboard(juce::JSON::toString(juce::var(o), true));
}

void PluginEditor::pasteChannel(int ch)
{
    const auto v = juce::JSON::parse(juce::SystemClipboard::getTextFromClipboard());
    if (v["format"].toString() != "Syd Drums channel" || !v["channel"].isObject())
        return;
    syd::ChannelParams sound;
    int curve = 0;
    juce::String name;
    Kit::channelFromVar(v["channel"], sound, curve, name);
    proc_.undoable([&] { proc_.loadChannel(ch, sound, curve, false, name); });
}

//==============================================================================
bool PluginEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    if (PP::kSingle)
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
    auto load = [safe = SafePointer<PluginEditor>(this)](const Kit& kit)
    {
        if (safe == nullptr)
            return;
        safe->proc_.undoable([&] { safe->proc_.loadKit(kit); });
        safe->proc_.setPresetRef({});
    };
    // Loads the program, after asking when the file has a wrong CRC or clamped values.
    auto loadProgram = [safe = SafePointer<PluginEditor>(this), load](const syd::ProgramResult& r, const juce::String& name)
    {
        if (safe == nullptr)
            return;
        const auto kit = Kit::fromProgram(r.program, UserBank::cleanName(name));
        if (r.warnings.empty())
        {
            load(kit);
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
                                     [load, kit](int result)
                                     {
                                         if (result == 1)
                                             load(kit);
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
    popup(menu, &content_->header, [bank, base, loadProgram](int result)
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
    const auto ref = proc_.presetRef();
    int slot = ref.bank == PP::kUserBank ? ref.index : proc_.userBank.firstInit();
    if (slot < 0)
        slot = 0;
    auto* window = new juce::AlertWindow("Save kit", "Store the kit in the USER bank.", juce::MessageBoxIconType::NoIcon, this);
    window->setLookAndFeel(&lnf_);
    saveWindow_ = window;
    const auto current = proc_.kitName();
    window->addTextEditor("name", current == Kit::kInitName ? "KIT " + juce::String(slot + 1) : current, "Name");
    juce::StringArray slots;
    for (int s = 0; s < UserBank::kSlots; ++s)
        slots.add(juce::String(s + 1).paddedLeft('0', 3) + "  " + proc_.userBank.name(s));
    window->addComboBox("slot", slots, "Slot (a stored kit in it is replaced)");
    if (auto* box = window->getComboBoxComponent("slot"))
        box->setSelectedItemIndex(slot, juce::dontSendNotification);
    window->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    window->enterModalState(true,
                            juce::ModalCallbackFunction::create([safe = SafePointer<PluginEditor>(this), window](int result)
                            {
                                if (safe == nullptr || result != 1)
                                    return;
                                const int s = juce::jmax(0, window->getComboBoxComponent("slot")->getSelectedItemIndex());
                                auto kit = safe->proc_.currentKit();
                                kit.name = UserBank::cleanName(window->getTextEditorContents("name"));
                                safe->proc_.userBank.store(s, kit);
                                safe->proc_.loadKit(safe->proc_.userBank.kit(s)); // the stored name
                                safe->proc_.setPresetRef({ PP::kUserBank, s });
                            }),
                            true);
#endif
}
