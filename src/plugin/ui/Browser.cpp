#include "Browser.h"

#include "UiText.h"
#if !SYD_SINGLE
#include "UserBank.h"
#endif

#include <map>
#include <set>

namespace ui
{
namespace
{
using PP = PluginProcessor;

// The browser's colours: the theme in use (decision 21). It uses the sheet's ground, ink (type
// and active fills), secondary (labels and outlines) and hairline.
const Palette& palette() { return theme::current(); }

constexpr float kLeft = 28.0f, kLeftWidth = 204.0f; // the left column, as on the pages
constexpr float kListX = 288.0f, kListRight = 1412.0f;
constexpr int kListTop = 102, kListBottomGap = 44;
constexpr int kTopY = 22, kBoxHeight = 26;
constexpr int kBankRow = 60, kGroupRow = 38, kKitRow = 30, kSoundRow = 28;
constexpr float kFromX = 440.0f, kWaveX = 640.0f; // SOUNDS columns, from the list's left edge

juce::String number3(int n) { return juce::String(n).paddedLeft('0', 3); }

juce::String waveText(const syd::ChannelParams& p)
{
    const int w = p[syd::Param::ToneWave];
    return uitext::waveCode(w) + " " + uitext::waveName(w).toUpperCase();
}

// A box with a 1 px outline and capitals inside; filled when on.
void drawBox(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool on, bool hover, const Palette& c)
{
    if (on)
    {
        g.setColour(c.ink);
        g.fillRect(r);
        g.setColour(c.ground);
    }
    else
    {
        g.setColour(hover ? c.ink : c.secondary);
        g.drawRect(r, 1.0f);
        g.setColour(c.ink);
    }
    drawText(g, text, r, label(14.0f, true), juce::Justification::centred);
}
} // namespace

//==============================================================================
// The scrolling list: draws only the rows in view and passes clicks to the browser.
class Browser::List final : public juce::Component
{
public:
    explicit List(Browser& b) : b_(b) {}

    void paint(juce::Graphics& g) override
    {
        const auto& c = palette();
        const auto clip = g.getClipBounds();
        const float w = float(getWidth());
        int first = juce::jmax(0, b_.rowAt(clip.getY()));
        for (int i = first; i < int(b_.rows_.size()); ++i)
        {
            const auto& r = b_.rows_[size_t(i)];
            if (r.y > clip.getBottom())
                break;
            const juce::Rectangle<float> area(0.0f, float(r.y), w, float(r.h));
            switch (r.kind)
            {
            case Row::kBank:
            {
                g.setColour(c.ink);
                const auto f = display(22.0f, 0.01f);
                g.setFont(f);
                g.drawSingleLineText(r.text, 16, r.y + 40);
                g.setColour(c.secondary);
                drawText(g, r.note, { 16.0f + textWidth(f, r.text) + 16.0f, float(r.y + 24), 300.0f, 20.0f }, label(14.0f));
                g.setColour(c.ink);
                g.fillRect(0.0f, area.getBottom() - 1.0f, w, 1.0f);
                break;
            }
            case Row::kGroup:
            {
                g.setColour(c.ink);
                const auto f = display(13.0f, 0.08f);
                drawText(g, r.text, { 16.0f, float(r.y + 14), 400.0f, 18.0f }, f);
                g.setColour(c.secondary);
                drawText(g, r.note, { 16.0f + textWidth(f, r.text) + 14.0f, float(r.y + 14), 200.0f, 18.0f }, label(13.0f));
                g.setColour(c.hairline);
                g.fillRect(0.0f, area.getBottom() - 1.0f, w, 1.0f);
                break;
            }
            case Row::kNote:
                g.setColour(c.secondary);
                drawText(g, r.text, area.withTrimmedLeft(16.0f), label(15.0f));
                break;
            case Row::kItem: paintItem(g, i, r, area, c); break;
            }
        }
    }

    void paintItem(juce::Graphics& g, int i, const Row& r, juce::Rectangle<float> area, const Palette& c)
    {
        const bool selected = i == b_.cursor_;
        const auto box = area.reduced(0.0f, 1.0f);
        if (selected)
        {
            g.setColour(c.ink);
            g.fillRect(box);
        }
        else if (i == b_.hoverRow_)
        {
            g.setColour(c.secondary);
            g.drawRect(box, 1.0f);
        }
        const auto main = selected ? c.ground : c.ink;
        const auto side = selected ? c.ground.withAlpha(0.8f) : c.secondary;
        if (i == b_.currentRow_)
        {
            g.setColour(main);
            g.fillEllipse(juce::Rectangle<float>(6.0f, 6.0f).withCentre({ 7.0f, area.getCentreY() }));
        }
        const float h = area.getHeight(), y = area.getY();
        if (b_.tab_ == kKits)
        {
            const Kit* kit = b_.kitOf(r);
            g.setColour(side);
            drawText(g, number3(r.index + 1), { 16.0f, y, 40.0f, h }, label(14.0f));
            g.setColour(main);
            drawText(g, r.text, { 60.0f, y, 340.0f, h }, display(15.0f, 0.01f));
            if (kit != nullptr)
            {
                const float x0 = 420.0f, cw = (area.getWidth() - 8.0f - x0) / 6.0f;
                g.setColour(side);
                for (int ch = 0; ch < syd::kNumChannels; ++ch)
                {
                    auto n = kit->channelNames[size_t(ch)].toUpperCase();
                    if (n.isEmpty())
                        n = uitext::waveCode(kit->channels[size_t(ch)][syd::Param::ToneWave]);
                    drawText(g, n, { x0 + cw * float(ch), y, cw - 10.0f, h }, label(14.0f));
                }
            }
            return;
        }
        const auto& s = b_.sounds_[size_t(r.sound)];
        const auto titleFont = label(16.0f, true);
        const juce::Rectangle<float> nameArea { 16.0f, y, kFromX - 36.0f, h };
        g.setColour(main);
        drawText(g, s.title.toUpperCase(), nameArea, titleFont);
        if (s.kit.isNotEmpty())
        {
            const float tw = textWidth(titleFont, s.title.toUpperCase());
            if (tw < nameArea.getWidth() - 40.0f)
            {
                g.setColour(side);
                drawText(g, kDot + " " + s.kit.toUpperCase(), nameArea.withTrimmedLeft(tw + 6.0f), label(16.0f));
            }
        }
        g.setColour(side);
        drawText(g, s.preset >= 0 ? juce::String("CHANNEL PRESET") : s.bank.toUpperCase(), { kFromX, y, 190.0f, h }, label(14.0f));
        drawText(g, waveText(s.params), { kWaveX, y, 280.0f, h }, label(14.0f));
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        b_.grabKeyboardFocus();
        const int row = b_.rowAt(e.y);
        if (row < 0 || b_.rows_[size_t(row)].kind != Row::kItem || e.mods.isPopupMenu())
            return;
        // the second click of a double-click loads; it doesn't restart the preview
        b_.moveCursor(row, e.getNumberOfClicks() < 2, false);
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        const int row = b_.rowAt(e.y);
        if (row >= 0 && b_.rows_[size_t(row)].kind == Row::kItem)
            b_.load(row);
    }

    void mouseMove(const juce::MouseEvent& e) override { setHover(b_.rowAt(e.y)); }
    void mouseExit(const juce::MouseEvent&) override { setHover(-1); }

private:
    void setHover(int row)
    {
        if (row >= 0 && b_.rows_[size_t(row)].kind != Row::kItem)
            row = -1;
        if (row == b_.hoverRow_)
            return;
        repaintRow(b_.hoverRow_);
        b_.hoverRow_ = row;
        repaintRow(row);
    }

    void repaintRow(int row)
    {
        if (row >= 0 && row < int(b_.rows_.size()))
            repaint(0, b_.rows_[size_t(row)].y, getWidth(), b_.rows_[size_t(row)].h);
    }

    Browser& b_;
};

//==============================================================================
Browser::Browser(Context& ctx, Host host) : ctx_(ctx), host_(std::move(host))
{
    list_ = std::make_unique<List>(*this);
    viewport_ = std::make_unique<juce::Viewport>();
    viewport_->setViewedComponent(list_.get(), false);
    viewport_->setScrollBarsShown(true, false);
    viewport_->setScrollBarThickness(8);
    lookAndFeelChanged();
    viewport_->setWantsKeyboardFocus(false);
    addAndMakeVisible(*viewport_);
    setWantsKeyboardFocus(true);
    if (PP::kSingle)
        tab_ = kSounds;
}

Browser::~Browser() = default;

void Browser::lookAndFeelChanged()
{
    // a theme change: the scroll bar takes the theme's colours
    auto& bar = viewport_->getVerticalScrollBar();
    bar.setColour(juce::ScrollBar::thumbColourId, palette().secondary.withAlpha(0.7f));
    bar.setColour(juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);
    repaint();
}

const Kit* Browser::kitOf(const Row& r) const
{
    if (r.bank == PP::kUserBank)
        return r.index >= 0 && r.index < int(userKits_.size()) ? &userKits_[size_t(r.index)] : nullptr;
    const auto& banks = presets::kitBanks();
    if (r.bank >= 0 && r.bank < int(banks.size()) && r.index >= 0 && r.index < int(banks[size_t(r.bank)].kits.size()))
        return &banks[size_t(r.bank)].kits[size_t(r.index)].kit;
    return nullptr;
}

std::string Browser::soundKey(const syd::ChannelParams& p, int curve)
{
    std::string k;
    k.reserve(80);
    for (const auto& info : syd::paramTable())
        if (info.id != syd::Param::EchoBpm)
        {
            k += std::to_string(p[info.id]);
            k += ',';
        }
    k += std::to_string(curve);
    return k;
}

void Browser::buildSounds()
{
    sounds_ = presets::sounds();
    builtInSounds_ = int(sounds_.size());
    soundKeys_.clear();
    for (const auto& s : sounds_)
        soundKeys_.push_back(soundKey(s.params, s.velocityCurve));
    userKits_.clear();
#if !SYD_SINGLE
    // the USER bank's kits, and their channels as sounds (those not already in the list)
    auto& bank = ctx_.proc.userBank;
    bank.reload();
    userKits_.resize(UserBank::kSlots);
    std::set<std::string> seen(soundKeys_.begin(), soundKeys_.end());
    for (int slot = 0; slot < UserBank::kSlots; ++slot)
    {
        if (bank.isInit(slot))
            continue;
        const auto kit = bank.kit(slot);
        userKits_[size_t(slot)] = kit;
        for (int ch = 0; ch < syd::kNumChannels; ++ch)
        {
            const auto key = soundKey(kit.channels[size_t(ch)], kit.velocityCurve[size_t(ch)]);
            if (!seen.insert(key).second)
                continue;
            Sound s;
            s.channelName = kit.channelNames[size_t(ch)];
            s.title = s.channelName.isNotEmpty() ? s.channelName.toUpperCase() : "CHANNEL " + juce::String(ch + 1);
            s.kit = kit.name;
            s.bank = "USER";
            s.role = presets::roleOfName(s.channelName);
            if (s.role.isEmpty())
                s.role = "OTHER";
            s.params = kit.channels[size_t(ch)];
            s.velocityCurve = kit.velocityCurve[size_t(ch)];
            sounds_.push_back(s);
            soundKeys_.push_back(key);
        }
    }
#else
    // the USER sounds (decision 24), all of them, in their own group
    auto& bank = ctx_.proc.userSounds;
    bank.reload();
    for (int slot = 0; slot < UserSounds::kSlots; ++slot)
    {
        if (bank.isInit(slot))
            continue;
        const auto e = bank.sound(slot);
        Sound s;
        s.title = e.name;
        s.bank = "USER";
        s.role = "USER";
        s.channelName = e.channelName;
        s.params = e.params;
        s.velocityCurve = e.velocityCurve;
        s.userSlot = slot;
        s.masterFx = e.masterFx;
        sounds_.push_back(s);
        soundKeys_.push_back(soundKey(s.params, s.velocityCurve));
    }
#endif
}

std::vector<juce::String> Browser::roles() const
{
    auto list = presets::soundRoles();
    if (PP::kSingle)
    {
        list.push_back("USER"); // always: empty, it says how to store one
        return list;
    }
    for (size_t i = size_t(builtInSounds_); i < sounds_.size(); ++i)
        if (sounds_[i].role == "OTHER")
        {
            list.push_back("OTHER");
            break;
        }
    return list;
}

void Browser::buildRows()
{
    rows_.clear();
    int y = 0;
    auto add = [&](Row r, int h)
    {
        r.y = y;
        r.h = h;
        y += h;
        rows_.push_back(std::move(r));
    };
    auto plural = [](int n, const char* one, const char* many) { return juce::String(n) + " " + (n == 1 ? one : many); };
    if (tab_ == kKits)
    {
        const auto& banks = presets::kitBanks();
        for (size_t b = 0; b < banks.size(); ++b)
        {
            const auto& bank = banks[b];
            add({ Row::kBank, bank.name, plural(int(bank.kits.size()), "KIT", "KITS") }, kBankRow);
            for (const auto& cat : bank.categories)
            {
                int n = 0;
                for (const auto& e : bank.kits)
                    n += e.category == cat ? 1 : 0;
                add({ Row::kGroup, cat.toUpperCase(), juce::String(n) }, kGroupRow);
                for (size_t i = 0; i < bank.kits.size(); ++i)
                    if (bank.kits[i].category == cat)
                    {
                        Row r { Row::kItem, bank.kits[i].kit.name };
                        r.bank = int(b);
                        r.index = int(i);
                        add(r, kKitRow);
                    }
            }
        }
        if (!PP::kSingle)
        {
            // the USER kits as buildSounds() read them; before the first open() there are none
            // (resized() builds the rows while the editor is made)
            std::vector<int> slots;
            for (size_t s = 0; s < userKits_.size(); ++s)
                if (userKits_[s].name != Kit::kInitName)
                    slots.push_back(int(s));
            add({ Row::kBank, "USER", plural(int(slots.size()), "KIT", "KITS") }, kBankRow);
            if (slots.empty())
                add({ Row::kNote, "NO KITS STORED YET. SAVE ON THE KIT PAGE STORES THE KIT YOU HEAR HERE" }, kKitRow + 10);
            for (int s : slots)
            {
                Row r { Row::kItem, userKits_[size_t(s)].name };
                r.bank = PP::kUserBank;
                r.index = s;
                add(r, kKitRow);
            }
        }
    }
    else
    {
        for (const auto& role : roles())
        {
            if (filter_.isNotEmpty() && role != filter_)
                continue;
            std::vector<int> items;
            for (size_t i = 0; i < sounds_.size(); ++i)
                if (sounds_[i].role == role)
                    items.push_back(int(i));
            if (items.empty() && PP::kSingle && role == "USER")
            {
                add({ Row::kGroup, role, plural(0, "SOUND", "SOUNDS") }, kGroupRow);
                add({ Row::kNote, "NO SOUNDS STORED YET. SAVE SOUND ON THE LEFT STORES THE SOUND YOU HEAR" }, kKitRow + 10);
                continue;
            }
            if (items.empty())
                continue;
            add({ Row::kGroup, role, plural(int(items.size()), "SOUND", "SOUNDS") }, kGroupRow);
            for (int i : items)
            {
                Row r { Row::kItem, sounds_[size_t(i)].name() };
                r.sound = i;
                add(r, kSoundRow);
            }
        }
    }
    hoverRow_ = -1;
    list_->setSize(juce::jmax(1, viewport_->getMaximumVisibleWidth()), juce::jmax(1, y + 24));
    list_->repaint();
}

void Browser::buildJumps()
{
    jumps_.clear();
    float y = 82.0f;
    auto add = [&](Jump j, float h)
    {
        j.area = { kLeft, y, kLeftWidth, h };
        y += h;
        jumps_.push_back(std::move(j));
    };
    if (tab_ == kKits)
    {
        for (size_t i = 0; i < rows_.size(); ++i)
        {
            const auto& r = rows_[i];
            if (r.kind == Row::kBank)
            {
                if (!jumps_.empty())
                    y += 10.0f;
                Jump j { r.text, r.note.upToFirstOccurrenceOf(" ", false, false), true, int(i) };
                add(j, 26.0f);
            }
            else if (r.kind == Row::kGroup)
                add({ r.text, r.note, false, int(i) }, 23.0f);
        }
        return;
    }
    int total = 0;
    std::map<juce::String, int> counts;
    for (const auto& s : sounds_)
    {
        ++counts[s.role];
        ++total;
    }
    Jump all { "ALL", juce::String(total) };
    add(all, 25.0f);
    for (const auto& role : roles())
        if (counts[role] > 0)
        {
            Jump j { role, juce::String(counts[role]) };
            j.role = role;
            add(j, 25.0f);
        }
}

void Browser::open(Tab t, int ch)
{
    target_ = juce::jlimit(0, PP::kChannels - 1, ch);
    buildSounds();
    if (PP::kSingle)
        t = kSounds;
    if (t == kSounds)
    {
        // the role of the target channel's name, when the list has it (a kick channel shows kicks);
        // a loaded USER sound shows the USER sounds
        auto role = presets::roleOfName(ctx_.proc.channelName(target_));
        if (PP::kSingle && ctx_.proc.presetRef().bank == PP::kUserSounds)
            role = "USER";
        if (role.isNotEmpty())
            filter_ = role;
    }
    shownRef_ = ctx_.proc.presetRef();
    shownTargetKey_.clear();
    tab_ = t == kKits ? kSounds : kKits; // so setTab rebuilds
    setTab(t);
}

void Browser::setTab(Tab t)
{
    if (PP::kSingle)
        t = kSounds;
    tab_ = t;
    buildRows();
    buildJumps();
    currentRow_ = tab_ == kKits ? currentKitRow() : currentSoundRow();
    cursor_ = currentRow_ >= 0 ? currentRow_ : itemRow(-1, 1);
    if (cursor_ >= 0)
    {
        const auto& r = rows_[size_t(cursor_)];
        viewport_->setViewPosition(0, juce::jmax(0, r.y - viewport_->getMaximumVisibleHeight() / 3));
    }
    repaint();
}

void Browser::setFilter(const juce::String& role)
{
    const int sound = cursor_ >= 0 ? rows_[size_t(cursor_)].sound : -1;
    filter_ = role;
    buildRows();
    currentRow_ = currentSoundRow();
    cursor_ = -1;
    for (size_t i = 0; i < rows_.size(); ++i)
        if (rows_[i].kind == Row::kItem && rows_[i].sound == sound)
            cursor_ = int(i);
    if (cursor_ < 0)
        cursor_ = itemRow(-1, 1);
    viewport_->setViewPosition(0, 0);
    if (cursor_ >= 0)
        moveCursor(cursor_, false, true);
    repaint();
}

int Browser::rowAt(int y) const
{
    int lo = 0, hi = int(rows_.size()) - 1, found = -1;
    while (lo <= hi)
    {
        const int mid = (lo + hi) / 2;
        if (rows_[size_t(mid)].y <= y)
        {
            found = mid;
            lo = mid + 1;
        }
        else
            hi = mid - 1;
    }
    if (found >= 0 && y >= rows_[size_t(found)].y + rows_[size_t(found)].h)
        return -1;
    return found;
}

int Browser::itemRow(int from, int delta) const
{
    for (int i = from + delta; i >= 0 && i < int(rows_.size()); i += delta)
        if (rows_[size_t(i)].kind == Row::kItem)
            return i;
    return -1;
}

int Browser::currentKitRow() const
{
    const auto ref = ctx_.proc.presetRef();
    if (ref.random)
        return -1;
    for (size_t i = 0; i < rows_.size(); ++i)
        if (rows_[i].kind == Row::kItem && rows_[i].bank == ref.bank && rows_[i].index == ref.index)
            return int(i);
    return -1;
}

int Browser::currentSoundRow() const
{
    const auto kit = ctx_.proc.currentKit();
    const auto key = soundKey(kit.channels[size_t(target_)], kit.velocityCurve[size_t(target_)]);
    // a loaded USER sound is found by its slot, also when a built-in sound is the same
    if (const auto ref = ctx_.proc.presetRef(); PP::kSingle && ref.bank == PP::kUserSounds)
        for (size_t i = 0; i < rows_.size(); ++i)
            if (rows_[i].kind == Row::kItem && sounds_[size_t(rows_[i].sound)].userSlot == ref.index
                && soundKeys_[size_t(rows_[i].sound)] == key)
                return int(i);
    for (size_t i = 0; i < rows_.size(); ++i)
        if (rows_[i].kind == Row::kItem && soundKeys_[size_t(rows_[i].sound)] == key)
            return int(i);
    return -1;
}

void Browser::moveCursor(int row, bool hear, bool scroll)
{
    if (row < 0 || row >= int(rows_.size()) || rows_[size_t(row)].kind != Row::kItem)
        return;
    cursor_ = row;
    if (scroll)
    {
        const auto& r = rows_[size_t(row)];
        const int top = viewport_->getViewPositionY(), h = viewport_->getMaximumVisibleHeight();
        if (r.y < top + 8)
            viewport_->setViewPosition(0, juce::jmax(0, r.y - 60));
        else if (r.y + r.h > top + h - 8)
            viewport_->setViewPosition(0, r.y + r.h - h + 60);
    }
    if (hear)
        preview(row);
    list_->repaint();
    repaint(0, 0, getWidth(), kListTop);
    repaint(juce::Rectangle<float>(kLeft, 70.0f, kLeftWidth, float(getHeight()) - 70.0f).toNearestInt());
}

void Browser::step(int delta, bool hear)
{
    int row = cursor_;
    if (row < 0)
        row = itemRow(-1, 1);
    else
        for (int k = 0; k < std::abs(delta); ++k)
            if (const int next = itemRow(row, delta > 0 ? 1 : -1); next >= 0)
                row = next;
    moveCursor(row, hear, true);
}

void Browser::preview(int row)
{
    if (!previewOn_ || row < 0)
        return;
    const auto& r = rows_[size_t(row)];
    if (tab_ == kKits)
    {
        if (const Kit* k = kitOf(r))
            ctx_.proc.previewKit(*k);
    }
    else
    {
        const auto& s = sounds_[size_t(r.sound)];
        ctx_.proc.previewSound(s.params, s.velocityCurve);
    }
}

void Browser::load(int row)
{
    if (row < 0 || row >= int(rows_.size()) || rows_[size_t(row)].kind != Row::kItem)
        return;
    const auto& r = rows_[size_t(row)];
    cursor_ = row;
    if (tab_ == kKits)
    {
        if (host_.loadKit)
            host_.loadKit(r.bank, r.index);
    }
    else if (host_.loadSound)
        host_.loadSound(sounds_[size_t(r.sound)], target_, r.sound < builtInSounds_ ? r.sound : -1);
    refresh();
    list_->repaint();
    repaint();
}

void Browser::selectEntry(int n)
{
    int row = itemRow(-1, 1);
    for (int k = 0; k < n && row >= 0; ++k)
        if (const int next = itemRow(row, 1); next >= 0)
            row = next;
    moveCursor(row, false, true);
}

void Browser::refresh()
{
    if (tab_ == kKits)
    {
        const auto ref = ctx_.proc.presetRef();
        if (ref != shownRef_)
        {
            shownRef_ = ref;
            currentRow_ = currentKitRow();
            if (currentRow_ >= 0)
                moveCursor(currentRow_, false, true); // the header's arrows step the cursor along
            list_->repaint();
        }
        return;
    }
    const auto kit = ctx_.proc.currentKit();
    const auto key = soundKey(kit.channels[size_t(target_)], kit.velocityCurve[size_t(target_)]) + "|"
                     + kit.channelNames[size_t(target_)].toStdString();
    if (key != shownTargetKey_)
    {
        shownTargetKey_ = key;
        currentRow_ = currentSoundRow();
        list_->repaint();
        repaint(0, 0, getWidth(), kListTop);
    }
}

//==============================================================================
juce::Rectangle<float> Browser::tabArea(int i) const { return { kLeft + 102.0f * float(i), float(kTopY), 102.0f, 30.0f }; }

juce::Rectangle<float> Browser::closeArea() const { return { kListRight - 64.0f, float(kTopY), 64.0f, float(kBoxHeight) }; }

juce::Rectangle<float> Browser::loadArea() const
{
    return { closeArea().getX() - 12.0f - 84.0f, float(kTopY), 84.0f, float(kBoxHeight) };
}

juce::Rectangle<float> Browser::targetArea(int ch) const
{
    const float w = 30.0f, x0 = loadArea().getX() - 20.0f - w * float(PP::kChannels);
    return { x0 + w * float(ch), float(kTopY), w, float(kBoxHeight) };
}

juce::Rectangle<float> Browser::previewArea() const
{
    const bool targets = tab_ == kSounds && !PP::kSingle;
    const float right = targets ? targetArea(0).getX() - 96.0f : loadArea().getX() - 20.0f;
    return { right - 92.0f, float(kTopY), 92.0f, float(kBoxHeight) };
}

juce::String Browser::headline() const
{
    if (cursor_ < 0 || cursor_ >= int(rows_.size()))
        return tab_ == kKits ? "KITS" : "SOUNDS";
    return rows_[size_t(cursor_)].text.toUpperCase();
}

juce::String Browser::subline() const
{
    if (cursor_ < 0 || cursor_ >= int(rows_.size()))
        return {};
    const auto& r = rows_[size_t(cursor_)];
    const auto dot = " " + kDot + " ";
    if (tab_ == kKits)
    {
        if (r.bank == PP::kUserBank)
            return "USER" + dot + "SLOT " + number3(r.index + 1);
        const auto& bank = presets::kitBanks()[size_t(r.bank)];
        return bank.name + dot + bank.kits[size_t(r.index)].category.toUpperCase() + dot + number3(r.index + 1) + " / "
               + juce::String(int(bank.kits.size()));
    }
    const auto& s = sounds_[size_t(r.sound)];
    if (s.userSlot >= 0) // a USER sound of Syd Drums Single
        return "USER SOUND" + dot + "SLOT " + number3(s.userSlot + 1) + dot + waveText(s.params);
    juce::String from = s.preset >= 0 ? juce::String("CHANNEL PRESET") : s.bank + " KIT " + s.kit.toUpperCase();
    return s.role + dot + from + dot + waveText(s.params);
}

void Browser::resized()
{
    viewport_->setBounds(int(kListX), kListTop, int(kListRight - kListX), juce::jmax(40, getHeight() - kListTop - kListBottomGap));
    buildRows();
}

void Browser::paint(juce::Graphics& g)
{
    const auto& c = palette();
    g.fillAll(c.ground);
    g.setColour(c.ink);
    g.fillRect(0, 0, getWidth(), 2);
    g.setColour(c.hairline);
    g.fillRect(259, 2, 1, getHeight() - 2);
    const bool over = isMouseOver(true);
    auto hover = [&](juce::Rectangle<float> r) { return over && r.contains(mouse_); };

    // left column: the tabs, then the bank index (KITS) or the role filters (SOUNDS)
    if (PP::kSingle)
    {
        g.setColour(c.ink);
        drawText(g, "SOUNDS", tabArea(0).withWidth(kLeftWidth), display(22.0f, 0.01f));
    }
    else
    {
        g.setColour(c.ink);
        g.drawRect(tabArea(0).getUnion(tabArea(1)), 1.0f);
        for (int i = 0; i < 2; ++i)
        {
            const auto r = tabArea(i);
            const bool on = int(tab_) == i;
            if (on)
                g.fillRect(r);
            g.setColour(on ? c.ground : (hover(r) ? c.ink : c.ink.withAlpha(0.92f)));
            drawText(g, i == 0 ? "KITS" : "SOUNDS", r, label(14.0f, true), juce::Justification::centred);
            g.setColour(c.ink);
        }
    }
    int activeBank = -1, activeGroup = -1;
    if (tab_ == kKits)
        for (size_t j = 0; j < jumps_.size(); ++j)
            if (jumps_[j].row <= cursor_)
                (jumps_[j].major ? activeBank : activeGroup) = int(j);
    if (activeGroup >= 0 && activeGroup < activeBank)
        activeGroup = -1;
    for (size_t j = 0; j < jumps_.size(); ++j)
    {
        const auto& jp = jumps_[j];
        const auto r = jp.area;
        if (tab_ == kSounds)
        {
            const bool on = jp.role == filter_;
            if (on)
            {
                g.setColour(c.ink);
                g.fillRect(r.reduced(0.0f, 1.0f));
            }
            g.setColour(on ? c.ground : (hover(r) ? c.ink : c.secondary));
            drawText(g, jp.text, r.withTrimmedLeft(10.0f).withTrimmedRight(50.0f), label(15.0f, on));
            drawText(g, jp.note, r.withTrimmedRight(10.0f), label(14.0f), juce::Justification::centredRight);
            continue;
        }
        const bool active = int(j) == activeBank || int(j) == activeGroup;
        if (jp.major)
        {
            g.setColour(active || hover(r) ? c.ink : c.secondary);
            drawText(g, jp.text, r.withTrimmedRight(30.0f), display(13.0f, 0.02f));
        }
        else
        {
            if (active)
            {
                g.setColour(c.ink);
                g.fillRect(r.getX(), r.getY() + 5.0f, 2.0f, r.getHeight() - 10.0f);
            }
            g.setColour(active || hover(r) ? c.ink : c.secondary);
            drawText(g, jp.text, r.withTrimmedLeft(12.0f).withTrimmedRight(50.0f), label(15.0f, active));
        }
        g.setColour(c.secondary);
        drawText(g, jp.note, r, label(14.0f), juce::Justification::centredRight);
    }
    {
        g.setColour(c.secondary);
        const char* const hints[] = { "CLICK OR UP / DOWN: HEAR IT", "DOUBLE-CLICK OR ENTER: LOAD", "ESC: BACK TO THE PAGE" };
        float y = float(getHeight()) - 44.0f - 3.0f * 19.0f;
        for (auto* h : hints)
        {
            drawText(g, h, { kLeft, y, kLeftWidth, 19.0f }, label(13.0f));
            y += 19.0f;
        }
    }

    // top of the list: the cursor's name large, what it is, and the actions
    const float textRight = previewArea().getX() - 24.0f;
    g.setColour(c.ink);
    drawText(g, headline(), { kListX, float(kTopY) - 4.0f, textRight - kListX, 32.0f }, display(22.0f, 0.01f));
    g.setColour(c.secondary);
    drawText(g, subline(), { kListX, float(kTopY) + 32.0f, textRight - kListX, 18.0f }, label(14.0f));

    drawBox(g, previewArea(), "PREVIEW", previewOn_, hover(previewArea()), c);
    if (tab_ == kSounds && !PP::kSingle)
    {
        g.setColour(c.secondary);
        drawText(g, "LOAD INTO", { targetArea(0).getX() - 90.0f, float(kTopY), 80.0f, float(kBoxHeight) }, label(14.0f),
                 juce::Justification::centredRight);
        g.setColour(c.secondary);
        g.drawRect(targetArea(0).getUnion(targetArea(PP::kChannels - 1)), 1.0f);
        for (int ch = 0; ch < PP::kChannels; ++ch)
        {
            const auto r = targetArea(ch);
            const bool on = ch == target_;
            if (on)
            {
                g.setColour(c.ink);
                g.fillRect(r);
            }
            g.setColour(on ? c.ground : (hover(r) ? c.ink : c.ink.withAlpha(0.92f)));
            drawText(g, juce::String(ch + 1), r, label(14.0f, true), juce::Justification::centred);
        }
        // the target channel's name under the boxes
        auto name = ctx_.proc.channelName(target_).toUpperCase();
        if (name.isEmpty())
            name = "CHANNEL " + juce::String(target_ + 1);
        g.setColour(c.secondary);
        drawText(g, name, targetArea(0).getUnion(targetArea(PP::kChannels - 1)).translated(0.0f, float(kBoxHeight) + 4.0f).withHeight(18.0f),
                 label(13.0f), juce::Justification::centred);
    }
    {
        // the main action: an ink outline, filled while the mouse is on it
        const auto r = loadArea();
        g.setColour(c.ink);
        if (hover(r))
        {
            g.fillRect(r);
            g.setColour(c.ground);
        }
        else
            g.drawRect(r, 1.0f);
        drawText(g, "LOAD", r, label(14.0f, true), juce::Justification::centred);
    }
    g.setColour(hover(closeArea()) ? c.ink : c.secondary);
    drawText(g, "CLOSE", closeArea(), label(14.0f, true, 0.08f), juce::Justification::centredRight);

    // column captions over the list
    g.setColour(c.secondary);
    const float cy = float(kListTop) - 20.0f;
    if (tab_ == kKits)
    {
        drawText(g, "#", { kListX + 16.0f, cy, 40.0f, 16.0f }, label(12.0f));
        drawText(g, "KIT", { kListX + 60.0f, cy, 200.0f, 16.0f }, label(12.0f));
        const float x0 = kListX + 420.0f, cw = (kListRight - kListX - 16.0f - 420.0f) / 6.0f;
        for (int ch = 0; ch < 6; ++ch)
            drawText(g, "CH " + juce::String(ch + 1), { x0 + cw * float(ch), cy, cw, 16.0f }, label(12.0f));
    }
    else
    {
        drawText(g, "SOUND", { kListX + 16.0f, cy, 200.0f, 16.0f }, label(12.0f));
        drawText(g, "FROM", { kListX + kFromX, cy, 190.0f, 16.0f }, label(12.0f));
        drawText(g, "WAVE", { kListX + kWaveX, cy, 200.0f, 16.0f }, label(12.0f));
    }
    g.setColour(c.hairline);
    g.fillRect(kListX, float(kListTop) - 1.0f, kListRight - kListX, 1.0f);
}

void Browser::mouseMove(const juce::MouseEvent& e)
{
    mouse_ = e.position;
    repaint(0, 0, getWidth(), kListTop);
    repaint(0, kListTop, 260, getHeight() - kListTop);
}

void Browser::mouseExit(const juce::MouseEvent&)
{
    mouse_ = { -1.0f, -1.0f };
    repaint();
}

void Browser::mouseUp(const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown())
        return;
    const auto p = e.position;
    if (!PP::kSingle)
        for (int i = 0; i < 2; ++i)
            if (tabArea(i).contains(p))
            {
                if (int(tab_) != i)
                    setTab(Tab(i));
                return;
            }
    for (const auto& j : jumps_)
        if (j.area.contains(p))
        {
            if (tab_ == kSounds)
                setFilter(j.role);
            else if (j.row >= 0)
                viewport_->setViewPosition(0, rows_[size_t(j.row)].y);
            repaint();
            return;
        }
    if (previewArea().contains(p))
    {
        previewOn_ = !previewOn_;
        if (!previewOn_)
            ctx_.proc.stopPreview();
        if (host_.previewChanged)
            host_.previewChanged(previewOn_);
        repaint();
        return;
    }
    if (tab_ == kSounds && !PP::kSingle)
        for (int ch = 0; ch < PP::kChannels; ++ch)
            if (targetArea(ch).contains(p))
            {
                target_ = ch;
                shownTargetKey_.clear();
                refresh();
                repaint();
                return;
            }
    if (loadArea().contains(p))
        load(cursor_);
    else if (closeArea().contains(p) && host_.close)
        host_.close();
}

bool Browser::keyPressed(const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    if (code == juce::KeyPress::upKey)
        step(-1, true);
    else if (code == juce::KeyPress::downKey)
        step(1, true);
    else if (code == juce::KeyPress::pageUpKey)
        step(-15, true);
    else if (code == juce::KeyPress::pageDownKey)
        step(15, true);
    else if (code == juce::KeyPress::homeKey)
        moveCursor(itemRow(-1, 1), true, true);
    else if (code == juce::KeyPress::endKey)
        moveCursor(itemRow(int(rows_.size()), -1), true, true);
    else if (code == juce::KeyPress::returnKey)
        load(cursor_);
    else if (code == juce::KeyPress::spaceKey)
        preview(cursor_);
    else if (code == juce::KeyPress::escapeKey)
    {
        if (host_.close)
            host_.close();
    }
    else if (code == juce::KeyPress::tabKey && !PP::kSingle)
        setTab(tab_ == kKits ? kSounds : kKits);
    else if ((code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey) && tab_ == kSounds && !jumps_.empty())
    {
        int i = 0;
        for (size_t j = 0; j < jumps_.size(); ++j)
            if (jumps_[j].role == filter_)
                i = int(j);
        i = juce::jlimit(0, int(jumps_.size()) - 1, i + (code == juce::KeyPress::rightKey ? 1 : -1));
        setFilter(jumps_[size_t(i)].role);
    }
    else
        return false;
    return true;
}

juce::String Browser::getTooltip()
{
    const auto p = getMouseXYRelative().toFloat();
    if (!PP::kSingle && tabArea(0).contains(p))
        return "Whole kits from the FACTORY, TECHNO/ELECTRO and USER banks (Tab switches)";
    if (!PP::kSingle && tabArea(1).contains(p))
        return "Single sounds, to load into one channel (Tab switches)";
    if (previewArea().contains(p))
        return previewOn_ ? "On: a click or the arrow keys play the kit or sound before you load it. Click to browse in silence"
                          : "Off: browse in silence. Click to hear what you select";
    if (tab_ == kSounds && !PP::kSingle)
        for (int ch = 0; ch < PP::kChannels; ++ch)
            if (targetArea(ch).contains(p))
            {
                const auto n = ctx_.proc.channelName(ch).toUpperCase();
                return "Load sounds into channel " + juce::String(ch + 1) + (n.isNotEmpty() ? " (" + n + ")" : juce::String())
                       + ". Its MIDI note, output, mute and solo stay";
            }
    if (loadArea().contains(p))
        return tab_ == kKits ? "Load the selected kit (Enter or double-click). Undo goes back"
                             : "Load the selected sound into channel " + juce::String(target_ + 1) + " (Enter or double-click). Undo goes back";
    if (closeArea().contains(p))
        return "Back to the page (Esc)";
    for (const auto& j : jumps_)
        if (j.area.contains(p))
            return tab_ == kKits ? "Jump to " + j.text : (j.role.isEmpty() ? juce::String("Every sound") : "Only " + j.text + " sounds");
    return {};
}
} // namespace ui
