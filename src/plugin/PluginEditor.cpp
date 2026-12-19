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
// velocity curves, channel names, echo tempo, and the master effects while KEEP MASTER FX is off
// (then they come with the preset). A renamed channel counts as a change.
bool sameKit(const Kit& a, const Kit& b, bool withEchoTempo, bool withMasterFx)
{
    if (withMasterFx && a.masterFx != b.masterFx)
        return false;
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

// the name field of a save window in the field colours of the alert window, not the sheet's
void styleSaveWindow(juce::AlertWindow& window)
{
    if (auto* te = window.getTextEditor("name"))
    {
        const auto& t = ui::theme::current();
        te->setColour(juce::TextEditor::backgroundColourId, t.fieldGround);
        te->setColour(juce::TextEditor::textColourId, t.fieldInk);
        te->setColour(juce::TextEditor::highlightColourId, ui::theme::currentId() == ui::theme::Id::red ? t.secondary : t.fieldInk.withAlpha(0.2f));
        te->setColour(juce::TextEditor::highlightedTextColourId, t.fieldInk);
        te->setColour(juce::TextEditor::outlineColourId, t.fieldGround);
        te->setColour(juce::TextEditor::focusedOutlineColourId, t.fieldGround);
        te->setColour(juce::CaretComponent::caretColourId, t.fieldInk);
        te->applyColourToAllText(t.fieldInk);
    }
}
} // namespace

//==============================================================================
// Everything at the design size; the editor scales it as a whole.
class PluginEditor::Content final : public juce::Component
{
public:
    Content(ui::Context& ctx, ui::Actions& actions, ui::Browser::Host browserHost)
        : strip(ctx, actions), header(ctx, actions), browser(ctx, std::move(browserHost))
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
        addChildComponent(browser);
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
            kit->setVisible(kitPage && !browserShown);
        }
        for (size_t i = 0; i < channels.size(); ++i)
        {
            auto& c = *channels[i];
            c.setBounds(0, 44 + kChannelHeaderHeight + 18, ui::kDesignWidth, ui::kDesignHeight - (44 + kChannelHeaderHeight + 18));
            c.setVisible(!browserShown && !kitPage && (PP::kSingle || int(i) == page - 1));
        }
        // the browser covers the page, below the same header
        const int top = kitPage ? 44 + kKitHeaderHeight + kKitHeaderGap : 44 + kChannelHeaderHeight + 18;
        browser.setBounds(0, top, ui::kDesignWidth, ui::kDesignHeight - top);
        browser.setVisible(browserShown);
        link.setBounds(ui::kDesignWidth - 28 - 120, ui::kDesignHeight - 14 - 17, 120, 17);
        link.toFront(false);
        header.repaint();
        strip.repaint();
    }

    void paint(juce::Graphics& g) override { g.fillAll(ui::theme::current().ground); }

    ui::StatusStrip strip;
    ui::Header header;
    std::unique_ptr<ui::KitPage> kit;
    std::vector<std::unique_ptr<ui::ChannelPage>> channels;
    ui::Browser browser;
    bool browserShown = false;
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
    a.presetMenu = [this](juce::Component*) { toggleBrowser(); };
    a.stepPreset = [this](int d) { stepPreset(d); };
    a.presetName = [this] { return presetName(); };
    a.presetPosition = [this] { return presetPosition(); };
    a.presetChanged = [this] { return presetChanged(); };
    a.saveKit = [this] { saveToUserBank(); };
    a.saveSound = [this] { saveSound(); };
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
    a.channelPresetMenu = [this](int ch, juce::Component*) { openBrowser(ui::Browser::kSounds, ch); };
    a.channelMenu = [this](int ch, juce::Component* t) { showChannelMenu(ch, t); };
    a.updateVersion = [this] { return updateVersion_; };
    a.openUpdate = [this]
    {
        if (updates_ != nullptr)
            updates_->downloadPage().launchInDefaultBrowser();
    };
    a.selectTheme = [this](ui::theme::Id id) { selectTheme(id, true); };

    ui::Browser::Host host;
    host.loadKit = [this](int bank, int index) { loadBankKit(bank, index); };
    host.loadSound = [this](const Sound& s, int ch, int index) { loadSound(s, ch, index); };
    host.close = [this] { closeBrowser(); };
    host.previewChanged = [this](bool on)
    {
        if (settings_ == nullptr)
            return;
        settings_->reload();
        settings_->setValue("preview", on);
        settings_->saveIfNeeded();
        settingsTime_ = settingsFile().getLastModificationTime();
    };
    analyser_ = std::make_unique<ui::HitAnalyser>();
    ctx_.analyser = analyser_.get();
    content_ = std::make_unique<Content>(ctx_, actions_, std::move(host));
    addAndMakeVisible(*content_);
    tooltip_ = std::make_unique<juce::TooltipWindow>(content_.get(), 600);

    // size: remembered per user, otherwise as large as the screen comfortably allows
    juce::PropertiesFile::Options options;
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    settings_ = std::make_unique<juce::PropertiesFile>(settingsFile(), options);
    settingsTime_ = settingsFile().getLastModificationTime();
    ui::theme::addListener(this);
    ui::theme::set(ui::theme::fromKey(settings_->getValue("theme"), ui::theme::currentId()));
    content_->browser.setPreviewOn(settings_->getBoolValue("preview", true));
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
    ui::theme::removeListener(this);
    stopTimer();
    if (width_ > 0 && settings_ != nullptr)
    {
        // read the file again first, so a theme chosen in another instance or in the other
        // plugin is kept
        settings_->reload();
        settings_->setValue(PP::kSingle ? "widthSingle" : "width", width_);
        settings_->saveIfNeeded();
    }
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
    ctx_.analyser = nullptr;
    analyser_.reset();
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

void PluginEditor::paint(juce::Graphics& g) { g.fillAll(ui::theme::current().ground); }

void PluginEditor::resized()
{
    content_->setTransform(juce::AffineTransform::scale(float(getWidth()) / float(ui::kDesignWidth)));
    if (proc_.wrapperType != juce::AudioProcessor::wrapperType_Undefined)
        width_ = getWidth(); // written when the editor closes
}

void PluginEditor::showPage(int pg)
{
    page_ = PP::kSingle ? 1 : juce::jlimit(0, PP::kChannels, pg);
    proc_.editorPage = page_;
    content_->browserShown = false; // another page closes the browser
    content_->layout(page_);
}

void PluginEditor::openBrowser(int tab, int ch)
{
    content_->browserShown = true;
    content_->layout(page_);
    content_->browser.open(tab == 0 ? ui::Browser::kKits : ui::Browser::kSounds, PP::kSingle ? 0 : ch);
    content_->browser.grabKeyboardFocus();
}

void PluginEditor::closeBrowser()
{
    if (!content_->browserShown)
        return;
    proc_.stopPreview();
    content_->browserShown = false;
    content_->layout(page_);
}

bool PluginEditor::browserOpen() const { return content_->browserShown; }

void PluginEditor::toggleBrowser()
{
    if (content_->browserShown)
        closeBrowser();
    else
        // the header names the kit, so it opens on KITS; SOUNDS then loads into the channel
        // whose page is open (channel 1 from the KIT page)
        openBrowser(PP::kSingle ? 1 : 0, juce::jmax(0, page_ - 1));
}

void PluginEditor::selectTheme(ui::theme::Id id, bool persist)
{
    ui::theme::set(id);
    if (persist && settings_ != nullptr)
    {
        settings_->reload();
        settings_->setValue("theme", ui::theme::key(id));
        settings_->saveIfNeeded();
        settingsTime_ = settingsFile().getLastModificationTime();
    }
}

void PluginEditor::themeChanged()
{
    lnf_.applyTheme();
    sendLookAndFeelChange();
    repaint();
}

void PluginEditor::readSharedSettings()
{
    // About once a second: when Interface.settings changed on disk (a theme chosen in Syd Drums
    // Single while Syd Drums is open, or the other way round), take its theme.
    if (++settingsPoll_ < 30 || settings_ == nullptr)
        return;
    settingsPoll_ = 0;
    const auto t = settingsFile().getLastModificationTime();
    if (t == settingsTime_)
        return;
    settingsTime_ = t;
    settings_->reload();
    ui::theme::set(ui::theme::fromKey(settings_->getValue("theme"), ui::theme::currentId()));
}

void PluginEditor::timerCallback()
{
    readSharedSettings();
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
    if (content_->browserShown)
        content_->browser.refresh();
    proc_.collectPreviews();
}

void PluginEditor::snapshotDemo(bool hover, int browserEntry, const juce::String& hoverId)
{
    // the level drawings of the page shown, rendered before the snapshot is taken
    for (int pass = 0; pass < 2; ++pass)
    {
        for (auto& c : content_->channels)
            if (c->isVisible())
                c->refresh();
        analyser_->waitUntilIdle(20000);
    }
    if (browserEntry >= 0 && content_->browserShown)
        content_->browser.selectEntry(browserEntry);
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
        if (visible(c) && (hoverId.isEmpty() ? c->target() == want
                                             : c->parameter() != nullptr && c->parameter()->paramID == hoverId))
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
    if (PP::kSingle && !ref.random)
    {
        if (ref.bank == PP::kChannelPresets && ref.index >= 0 && ref.index < int(presets::channelPresets().size()))
            return presets::channelPresets()[size_t(ref.index)].name;
        if (ref.bank == PP::kSounds && ref.index >= 0 && ref.index < int(presets::sounds().size()))
            return presets::sounds()[size_t(ref.index)].name();
#if SYD_SINGLE
        if (ref.bank == PP::kUserSounds && ref.index >= 0 && ref.index < UserSounds::kSlots)
            return proc_.userSounds.name(ref.index);
#endif
    }
    return proc_.kitName();
}

juce::String PluginEditor::presetPosition() const
{
    const auto ref = proc_.presetRef();
    if (ref.random)
        return {}; // a random kit is no preset
    const auto& banks = presets::kitBanks();
    if (ref.bank >= 0 && ref.bank < int(banks.size()))
        return banks[size_t(ref.bank)].name + " " + ui::kDot + " " + juce::String(ref.index + 1) + " / " + juce::String(int(banks[size_t(ref.bank)].kits.size()));
    if (ref.bank == PP::kUserBank)
        return "USER " + ui::kDot + " " + juce::String(ref.index + 1) + " / " + juce::String(UserBank::kSlots);
#if SYD_SINGLE
    // a USER sound: its place among the stored ones
    if (ref.bank == PP::kUserSounds)
    {
        int n = 0, pos = 0;
        for (int s = 0; s < UserSounds::kSlots; ++s)
            if (!proc_.userSounds.isInit(s))
            {
                ++n;
                if (s == ref.index)
                    pos = n;
            }
        return pos > 0 ? "USER " + ui::kDot + " " + juce::String(pos) + " / " + juce::String(n) : juce::String();
    }
#endif
    // a sound: its role and place among the sounds of that role
    juce::String role;
    int index = -1;
    if (ref.bank == PP::kSounds && ref.index >= 0 && ref.index < int(presets::sounds().size()))
        index = ref.index;
    else if (ref.bank == PP::kChannelPresets)
        for (size_t i = 0; i < presets::sounds().size(); ++i)
            if (presets::sounds()[i].preset == ref.index && ref.index >= 0)
                index = int(i);
    if (index < 0)
        return {};
    role = presets::sounds()[size_t(index)].role;
    int n = 0, pos = 0;
    for (int i = 0; i < int(presets::sounds().size()); ++i)
        if (presets::sounds()[size_t(i)].role == role)
        {
            ++n;
            if (i == index)
                pos = n;
        }
    return role + " " + ui::kDot + " " + juce::String(pos) + " / " + juce::String(n);
}

bool PluginEditor::presetChanged() const
{
    const auto ref = proc_.presetRef();
    if (ref.random)
        return false; // "RANDOM KIT" is not based on a preset
    const auto now = proc_.currentKit();
    const bool fx = !proc_.keepMasterFx();
    const auto& banks = presets::kitBanks();
    if (ref.bank >= 0 && ref.bank < int(banks.size()) && ref.index >= 0 && ref.index < int(banks[size_t(ref.bank)].kits.size()))
        return !sameKit(now, banks[size_t(ref.bank)].kits[size_t(ref.index)].kit, true, fx);
#if !SYD_SINGLE
    if (ref.bank == PP::kUserBank && ref.index >= 0 && ref.index < UserBank::kSlots)
        return !sameKit(now, proc_.userBank.kit(ref.index), true, fx);
#endif
    auto channelIs = [&now, fx](const syd::ChannelParams& params, int curve, const juce::String& name, const Kit::MasterFx& masterFx)
    {
        Kit k = now;
        k.channels[0] = params;
        k.velocityCurve[0] = curve;
        k.channelNames[0] = name;
        k.masterFx = masterFx;
        return sameKit(now, k, false, fx);
    };
    if (ref.bank == PP::kChannelPresets && ref.index >= 0 && ref.index < int(presets::channelPresets().size()))
    {
        const auto& p = presets::channelPresets()[size_t(ref.index)];
        return !channelIs(p.params, p.velocityCurve, p.channelName, Kit::masterFxOff());
    }
    if (ref.bank == PP::kSounds && ref.index >= 0 && ref.index < int(presets::sounds().size()))
    {
        const auto& p = presets::sounds()[size_t(ref.index)];
        return !channelIs(p.params, p.velocityCurve, p.channelName, Kit::masterFxOff());
    }
#if SYD_SINGLE
    if (ref.bank == PP::kUserSounds && ref.index >= 0 && ref.index < UserSounds::kSlots && !proc_.userSounds.isInit(ref.index))
    {
        const auto p = proc_.userSounds.sound(ref.index);
        return !channelIs(p.params, p.velocityCurve, p.channelName, p.masterFx);
    }
#endif
    return !sameKit(now, proc_.baselineKit(), true, fx);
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
    proc_.undoable([&]
    {
        proc_.loadKit(kit);
        proc_.setPresetRef({ bank, index });
    });
}

// A sound of the browser into one channel: its sound, velocity curve and name; the channel's
// MIDI note, output, mute and solo stay. One undo step. In Syd Drums Single the sound is the preset.
void PluginEditor::loadSound(const Sound& sound, int ch, int builtInIndex)
{
    proc_.undoable([&]
    {
        proc_.loadChannel(ch, sound.params, sound.velocityCurve, true, sound.channelName, sound.masterFx);
        if (PP::kSingle)
        {
            if (sound.userSlot >= 0)
                proc_.setPresetRef({ PP::kUserSounds, sound.userSlot });
            else if (sound.preset >= 0)
                proc_.setPresetRef({ PP::kChannelPresets, sound.preset });
            else if (builtInIndex >= 0)
                proc_.setPresetRef({ PP::kSounds, builtInIndex });
            else
                proc_.setPresetRef({});
        }
    });
}

void PluginEditor::stepPreset(int delta)
{
    if (delta == 0)
        return;
    const auto ref = proc_.presetRef();
    if (PP::kSingle)
    {
#if SYD_SINGLE
        // from a USER sound through the other USER sounds
        if (ref.bank == PP::kUserSounds)
        {
            auto& bank = proc_.userSounds;
            bank.reload();
            int slot = ref.index;
            for (int step = 0; step < std::abs(delta); ++step)
                for (int k = 1; k <= UserSounds::kSlots; ++k)
                {
                    const int s = wrap(slot + (delta > 0 ? k : -k), UserSounds::kSlots);
                    if (!bank.isInit(s))
                    {
                        slot = s;
                        break;
                    }
                }
            if (slot >= 0 && slot < UserSounds::kSlots && !bank.isInit(slot))
                loadSound(userSound(slot), 0, -1);
            return;
        }
#endif
        // through the sounds of the loaded sound's role (all kicks, all hats, ...), from that sound
        const auto& list = presets::sounds();
        const int n = int(list.size());
        if (n == 0)
            return;
        int at = -1;
        if (ref.bank == PP::kSounds)
            at = ref.index;
        else if (ref.bank == PP::kChannelPresets)
            for (int i = 0; i < n && at < 0; ++i)
                if (list[size_t(i)].preset == ref.index)
                    at = i;
        int idx = at >= 0 ? at : (delta > 0 ? n - 1 : 0);
        const auto role = at >= 0 ? list[size_t(at)].role : juce::String();
        for (int step = 0; step < std::abs(delta); ++step)
            for (int k = 1; k <= n; ++k)
            {
                const int i = wrap(idx + (delta > 0 ? k : -k), n);
                if (role.isEmpty() || list[size_t(i)].role == role)
                {
                    idx = i;
                    break;
                }
            }
        loadSound(list[size_t(idx)], 0, idx);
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
        if ((slot != ref.index || ref.random) && slot >= 0 && !proc_.userBank.isInit(slot))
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

void PluginEditor::showMainMenu(juce::Component* target)
{
    juce::PopupMenu menu;
    menu.addItem(PP::kSingle ? "Browse sounds" : "Browse kits and sounds", [this] { openBrowser(PP::kSingle ? 1 : 0, juce::jmax(0, page_ - 1)); });
    if (PP::kSingle)
    {
        menu.addItem("Init sound", [this]
        {
            proc_.undoable([this]
            {
                proc_.loadChannel(0, syd::ChannelParams {}, 0, true, juce::String(), Kit::masterFxOff());
                proc_.setPresetRef({});
            });
        });
        menu.addItem("Save sound...", [this] { saveSound(); });
    }
    else
    {
        menu.addItem("Save to USER bank...", [this] { saveToUserBank(); });
        menu.addItem("Init kit", [this]
        {
            proc_.undoable([this]
            {
                proc_.loadKit(Kit {});
                proc_.setPresetRef({});
            });
        });
        menu.addItem("Import .nd2p or .nd2_bank...", [this] { chooseImportFile(); });
        menu.addSeparator();

        juce::PopupMenu outputs;
        outputs.addItem("Each channel to its own output (1 to OUT 1, 2 to OUT 2, ...)", [this] { proc_.routeChannels(true); });
        outputs.addItem("All channels to the main output", [this] { proc_.routeChannels(false); });
        menu.addSubMenu("Outputs", outputs);

        // the default setup (outputs, MIDI notes, chromatic, MIDI IN) for new instances
        juce::PopupMenu defaults;
        defaults.addSectionHeader("MIDI notes, chromatic, outputs and MIDI IN");
        defaults.addItem("Use this setup for every new Syd Drums", [this]
        {
            proc_.saveSetupAsDefault();
            juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                             .withIconType(juce::MessageBoxIconType::NoIcon)
                                             .withTitle("Default setup")
                                             .withMessage("Every new Syd Drums now starts with these MIDI notes, chromatic settings, "
                                                          "outputs and MIDI IN. Projects you already have keep their own setup.")
                                             .withButton("OK", 1)
                                             .withAssociatedComponent(this),
                                         nullptr);
        });
        defaults.addItem("Use the standard setup again (notes 36 to 41, all on MAIN)", PP::hasDefaultSetup(), false, [] { PP::clearDefaultSetup(); });
        menu.addSubMenu("Default setup", defaults);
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
    m.addItem("Browse sounds...", [this, ch] { openBrowser(1, ch); });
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
        proc_.markRandomKit(); // the header shows RANDOM KIT, not the preset it started from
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

#if SYD_SINGLE
Sound PluginEditor::userSound(int slot) const
{
    const auto e = proc_.userSounds.sound(slot);
    Sound s;
    s.title = e.name;
    s.bank = "USER";
    s.role = "USER";
    s.channelName = e.channelName;
    s.params = e.params;
    s.velocityCurve = e.velocityCurve;
    s.userSlot = slot;
    s.masterFx = e.masterFx;
    return s;
}
#endif

// SAVE SOUND (Syd Drums Single, decision 24): the sound, its channel name and the master effects
// into a USER sound slot; the stored sound is then the preset.
void PluginEditor::saveSound()
{
#if SYD_SINGLE
    auto& bank = proc_.userSounds;
    bank.reload();
    const auto ref = proc_.presetRef();
    int slot = ref.bank == PP::kUserSounds && !ref.random ? ref.index : bank.firstInit();
    if (slot < 0)
        slot = 0;
    auto* window = new juce::AlertWindow("Save sound", "Store the sound and the master effects as a USER sound.",
                                         juce::MessageBoxIconType::NoIcon, this);
    window->setLookAndFeel(&lnf_);
    saveWindow_ = window;
    auto current = proc_.channelName(0).toUpperCase();
    if (current.isEmpty())
        current = "SOUND " + juce::String(slot + 1);
    window->addTextEditor("name", current, "Name");
    styleSaveWindow(*window);
    juce::StringArray slots;
    for (int s = 0; s < UserSounds::kSlots; ++s)
        slots.add(juce::String(s + 1).paddedLeft('0', 3) + "  " + bank.name(s));
    window->addComboBox("slot", slots, "Slot (a stored sound in it is replaced)");
    if (auto* box = window->getComboBoxComponent("slot"))
        box->setSelectedItemIndex(slot, juce::dontSendNotification);
    window->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    window->enterModalState(true,
                            juce::ModalCallbackFunction::create([safe = SafePointer<PluginEditor>(this), window](int result)
                            {
                                if (safe == nullptr || result != 1)
                                    return;
                                auto& p = safe->proc_;
                                const int s = juce::jmax(0, window->getComboBoxComponent("slot")->getSelectedItemIndex());
                                const auto kit = p.currentKit();
                                UserSounds::Entry e;
                                e.name = UserBank::cleanName(window->getTextEditorContents("name"));
                                e.channelName = e.name;
                                e.params = kit.channels[0];
                                e.velocityCurve = kit.velocityCurve[0];
                                e.masterFx = kit.masterFx;
                                p.userSounds.store(s, e);
                                // the stored name becomes the channel name; one undo step
                                p.undoable([&]
                                {
                                    p.loadChannel(0, e.params, e.velocityCurve, true, p.userSounds.sound(s).channelName);
                                    p.setPresetRef({ PP::kUserSounds, s });
                                });
                            }),
                            true);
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
    styleSaveWindow(*window);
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
