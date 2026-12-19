#include "Theme.h"

#include "SydUiData.h"

#include <array>
#include <map>

namespace ui
{
namespace
{
juce::Colour rgb(juce::uint32 v) { return juce::Colour(0xff000000 | v); }

Palette makePalette(theme::Id id)
{
    Palette p;
    switch (id)
    {
    case theme::Id::red: // decision 18, unchanged
        p.ground = rgb(0xb9031a);
        p.ink = rgb(0xffffff);
        p.secondary = rgb(0xf6c7cd);
        p.mutedGround = rgb(0x8e0214);
        p.mutedNumeral = rgb(0xd98a94);
        p.strip = rgb(0x140a0b);
        p.stripSecondary = p.secondary;
        p.stripLine = rgb(0x3a2023);
        p.stripRing = rgb(0x6e3238);
        p.stripMuted = rgb(0x8a5a5f);
        p.stripSelected = rgb(0x2a1416);
        p.menuHighlight = p.ground;
        p.tooltip = p.tooltipOutline = p.mutedGround;
        p.fieldInk = p.ground;
        break;
    case theme::Id::black:
        p.ground = rgb(0x0b0b0c);
        p.ink = rgb(0xffffff);
        p.secondary = rgb(0xb8b8be);
        p.mutedGround = rgb(0x26262a);
        p.mutedNumeral = rgb(0x808088);
        p.strip = rgb(0x202024);
        p.stripSecondary = p.secondary;
        p.stripLine = rgb(0x3a3a40);
        p.stripRing = rgb(0x5c5c64);
        p.stripMuted = rgb(0x8c8c94);
        p.stripSelected = rgb(0x303036);
        p.menuHighlight = rgb(0x45454c);
        p.tooltip = rgb(0x303036);
        p.tooltipOutline = rgb(0x45454c);
        p.fieldInk = p.ground;
        break;
    case theme::Id::white:
        p.ground = rgb(0xffffff);
        p.ink = rgb(0x111111);
        p.secondary = rgb(0x5c5c63);
        p.mutedGround = rgb(0xe3e3e6);
        p.mutedNumeral = rgb(0x76767e);
        p.strip = rgb(0x141414);
        p.stripSecondary = rgb(0xc4c4c9);
        p.stripLine = rgb(0x38383c);
        p.stripRing = rgb(0x64646a);
        p.stripMuted = rgb(0x8c8c94);
        p.stripSelected = rgb(0x2c2c2e);
        p.menuHighlight = rgb(0x3a3a3e);
        p.tooltip = p.tooltipOutline = p.strip;
        p.fieldInk = p.ink;
        break;
    }
    p.hairline = p.ink.withAlpha(0.35f);
    p.track = p.ink.withAlpha(0.22f);
    p.stripInk = rgb(0xffffff);
    p.menu = p.strip;
    p.menuInk = p.stripInk;
    p.menuSecondary = p.stripSecondary;
    p.menuLine = p.stripLine;
    p.menuMuted = p.stripMuted;
    p.tooltipInk = rgb(0xffffff);
    p.clip = rgb(0xffd84d);
    p.clipInk = p.strip;
    p.fieldGround = rgb(0xffffff);
    return p;
}

const std::array<Palette, theme::kCount>& palettes()
{
    static const std::array<Palette, theme::kCount> all { makePalette(theme::Id::red), makePalette(theme::Id::black),
                                                          makePalette(theme::Id::white) };
    return all;
}

theme::Id currentTheme = theme::Id::red;
juce::Array<theme::Listener*>& listeners()
{
    static juce::Array<theme::Listener*> l;
    return l;
}
juce::Typeface::Ptr load(const char* data, int size) { return juce::Typeface::createSystemTypefaceFor(data, size_t(size)); }

// The logo file is white type on exactly #B9031A. Each pixel is red + a * (white - red); a,
// found per pixel by least squares over the three channels, becomes the mask's alpha, so the
// anti-aliased edges keep their exact blend in every theme.
juce::Image logoMask()
{
    const auto src = juce::ImageCache::getFromMemory(SydUiData::syddrumslogo_png, SydUiData::syddrumslogo_pngSize);
    if (!src.isValid())
        return {};
    juce::Image mask(juce::Image::SingleChannel, src.getWidth(), src.getHeight(), false);
    const juce::Image::BitmapData in(src, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData out(mask, juce::Image::BitmapData::writeOnly);
    constexpr float r0 = 185.0f, g0 = 3.0f, b0 = 26.0f;
    constexpr float dr = 255.0f - r0, dg = 255.0f - g0, db = 255.0f - b0;
    constexpr float norm = 1.0f / (dr * dr + dg * dg + db * db);
    for (int y = 0; y < src.getHeight(); ++y)
        for (int x = 0; x < src.getWidth(); ++x)
        {
            const auto c = in.getPixelColour(x, y);
            const float a = ((float(c.getRed()) - r0) * dr + (float(c.getGreen()) - g0) * dg + (float(c.getBlue()) - b0) * db) * norm;
            *out.getPixelPointer(x, y) = juce::uint8(juce::jlimit(0, 255, juce::roundToInt(a * 255.0f)));
        }
    return mask;
}
} // namespace

// Never in a static: see LookAndFeel::resources_. Without an open editor, display() and label()
// load the fonts for the call (the tools).
struct Resources
{
    juce::Typeface::Ptr michroma = load(SydUiData::MichromaRegular_ttf, SydUiData::MichromaRegular_ttfSize);
    juce::Typeface::Ptr medium = load(SydUiData::BarlowCondensedMedium_ttf, SydUiData::BarlowCondensedMedium_ttfSize);
    juce::Typeface::Ptr semiBold = load(SydUiData::BarlowCondensedSemiBold_ttf, SydUiData::BarlowCondensedSemiBold_ttfSize);
    juce::Image logo = logoMask();
    juce::Image logoScaled; // downscaled for the size it was drawn at last
};

bool resourcesLoaded() { return juce::SharedResourcePointer<Resources>::getSharedObjectWithoutCreating().has_value(); }

namespace theme
{
namespace
{
Palette live = makePalette(Id::red);
}

const Palette& current() { return live; }
Id currentId() { return currentTheme; }
const Palette& palette(Id id) { return palettes()[size_t(juce::jlimit(0, kCount - 1, int(id)))]; }

void set(Id id)
{
    if (id == currentTheme)
        return;
    currentTheme = id;
    live = palette(id);
    for (auto* l : listeners())
        l->themeChanged();
}

juce::String key(Id id) { return id == Id::black ? "black" : id == Id::white ? "white" : "red"; }

Id fromKey(const juce::String& k, Id fallback)
{
    for (int i = 0; i < kCount; ++i)
        if (k == key(Id(i)))
            return Id(i);
    return fallback;
}

juce::String name(Id id) { return id == Id::black ? "Black theme" : id == Id::white ? "White theme" : "Red theme"; }

void addListener(Listener* l) { listeners().addIfNotAlreadyThere(l); }
void removeListener(Listener* l) { listeners().removeFirstMatchingValue(l); }
} // namespace theme

juce::Font display(float px, float tracking)
{
    const juce::SharedResourcePointer<Resources> r;
    return juce::Font(juce::FontOptions(r->michroma).withPointHeight(px).withKerningFactor(tracking));
}

juce::Font label(float px, bool semiBold, float tracking)
{
    const juce::SharedResourcePointer<Resources> r;
    return juce::Font(juce::FontOptions(semiBold ? r->semiBold : r->medium)
                          .withPointHeight(px)
                          .withKerningFactor(tracking)
                          .withFeatureEnabled("tnum"));
}

float textWidth(const juce::Font& font, const juce::String& text) { return juce::GlyphArrangement::getStringWidth(font, text); }

void drawText(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, const juce::Font& font,
              juce::Justification just)
{
    g.setFont(font);
    const float w = textWidth(font, text);
    if (w <= area.getWidth() + 0.5f)
    {
        g.drawText(text, area, just, false);
        return;
    }
    const float scale = juce::jmax(0.8f, area.getWidth() / w);
    g.setFont(font.withHorizontalScale(scale));
    g.drawText(text, area, just, true);
}

void drawLogo(juce::Graphics& g, juce::Rectangle<float> area)
{
    const juce::SharedResourcePointer<Resources> r;
    const juce::Image& source = r->logo;
    juce::Image& scaled = r->logoScaled;
    if (!source.isValid())
        return;
    const float aspect = float(source.getHeight()) / float(source.getWidth());
    area = area.withHeight(area.getWidth() * aspect);
    const float pixelScale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int w = juce::jlimit(16, source.getWidth(), juce::roundToInt(area.getWidth() * pixelScale));
    if (scaled.getWidth() != w)
    {
        // step down by halves first, then once to the exact size: sharp without aliasing
        auto img = source;
        while (img.getWidth() / 2 >= w * 2)
            img = img.rescaled(img.getWidth() / 2, img.getHeight() / 2, juce::Graphics::highResamplingQuality);
        scaled = img.rescaled(w, juce::jmax(1, juce::roundToInt(float(w) * aspect)), juce::Graphics::highResamplingQuality);
    }
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setColour(theme::current().ink);
    g.drawImage(scaled, area, juce::RectanglePlacement::stretchToFit, true);
}

void drawChevron(juce::Graphics& g, juce::Rectangle<float> area, bool right, juce::Colour c)
{
    // the sketch's 12 x 12 path: M8 1 3 6l5 5 (left) and M4 1l5 5-5 5 (right), stroke 1.8
    const float s = juce::jmin(area.getWidth(), area.getHeight()) / 12.0f;
    const auto o = area.getCentre() - juce::Point<float>(6.0f * s, 6.0f * s);
    juce::Path p;
    if (right)
    {
        p.startNewSubPath(o + juce::Point<float>(4 * s, 1 * s));
        p.lineTo(o + juce::Point<float>(9 * s, 6 * s));
        p.lineTo(o + juce::Point<float>(4 * s, 11 * s));
    }
    else
    {
        p.startNewSubPath(o + juce::Point<float>(8 * s, 1 * s));
        p.lineTo(o + juce::Point<float>(3 * s, 6 * s));
        p.lineTo(o + juce::Point<float>(8 * s, 11 * s));
    }
    g.setColour(c);
    g.strokePath(p, juce::PathStrokeType(1.8f * s));
}

//==============================================================================
LookAndFeel::LookAndFeel() { applyTheme(); }

LookAndFeel::~LookAndFeel() = default;

void LookAndFeel::applyTheme()
{
    const auto& t = theme::current();
    setColour(juce::PopupMenu::backgroundColourId, t.menu);
    setColour(juce::PopupMenu::textColourId, t.menuInk);
    setColour(juce::PopupMenu::headerTextColourId, t.menuSecondary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, t.menuHighlight);
    setColour(juce::PopupMenu::highlightedTextColourId, t.menuInk);
    setColour(juce::TooltipWindow::backgroundColourId, t.tooltip);
    setColour(juce::TooltipWindow::textColourId, t.tooltipInk);
    setColour(juce::TooltipWindow::outlineColourId, t.tooltipOutline);
    // text entry over a value on the sheet: an ink field with ground-coloured text
    setColour(juce::TextEditor::backgroundColourId, t.ink);
    setColour(juce::TextEditor::textColourId, t.ground);
    setColour(juce::TextEditor::highlightColourId, t.secondary);
    setColour(juce::TextEditor::highlightedTextColourId, t.ground);
    setColour(juce::TextEditor::outlineColourId, t.ink);
    setColour(juce::TextEditor::focusedOutlineColourId, t.ink);
    setColour(juce::CaretComponent::caretColourId, t.ground);
    setColour(juce::AlertWindow::backgroundColourId, t.menu);
    setColour(juce::AlertWindow::textColourId, t.menuInk);
    setColour(juce::AlertWindow::outlineColourId, t.menuHighlight);
    setColour(juce::TextButton::buttonColourId, t.menuHighlight);
    setColour(juce::TextButton::buttonOnColourId, t.menuInk);
    setColour(juce::TextButton::textColourOffId, t.menuInk);
    setColour(juce::TextButton::textColourOnId, t.menuHighlight);
    setColour(juce::ComboBox::backgroundColourId, t.fieldGround);
    setColour(juce::ComboBox::textColourId, t.fieldInk);
    setColour(juce::ComboBox::outlineColourId, t.fieldGround);
    setColour(juce::ComboBox::arrowColourId, t.fieldInk);
    setColour(juce::Label::textColourId, t.menuInk);
    setColour(juce::ResizableWindow::backgroundColourId, t.ground);
}

juce::Font LookAndFeel::getPopupMenuFont() { return label(16.0f); }

void LookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(theme::current().menu);
    g.setColour(theme::current().menuLine);
    g.drawRect(0, 0, width, height, 1);
}

void LookAndFeel::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                    bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                    const juce::String& shortcutKeyText, const juce::Drawable*, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour(theme::current().menuLine);
        g.fillRect(area.reduced(8, 0).withHeight(1).withY(area.getCentreY()));
        return;
    }
    auto r = area.toFloat();
    if (isHighlighted && isActive)
    {
        g.setColour(theme::current().menuHighlight);
        g.fillRect(r);
    }
    auto c = textColour != nullptr ? *textColour : theme::current().menuInk;
    if (!isActive)
        c = theme::current().menuMuted;
    r.removeFromLeft(10.0f);
    auto tick = r.removeFromLeft(12.0f);
    if (isTicked)
    {
        g.setColour(c);
        g.fillEllipse(tick.withSizeKeepingCentre(6.0f, 6.0f));
    }
    r.removeFromLeft(6.0f);
    if (hasSubMenu)
        drawChevron(g, r.removeFromRight(22.0f).withSizeKeepingCentre(10.0f, 10.0f), true, c);
    g.setColour(c);
    g.setFont(getPopupMenuFont());
    if (shortcutKeyText.isNotEmpty())
    {
        g.setColour(theme::current().menuSecondary);
        g.drawText(shortcutKeyText, r.removeFromRight(80.0f), juce::Justification::centredRight);
        g.setColour(c);
    }
    g.drawText(text, r, juce::Justification::centredLeft, true);
}

void LookAndFeel::drawPopupMenuSectionHeader(juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& sectionName)
{
    g.setColour(theme::current().menuSecondary);
    g.setFont(label(13.0f, true, 0.08f));
    g.drawText(sectionName.toUpperCase(), area.reduced(28, 0).withTrimmedTop(4), juce::Justification::centredLeft, true);
}

void LookAndFeel::getIdealPopupMenuItemSize(const juce::String& text, bool isSeparator, int, int& idealWidth, int& idealHeight)
{
    if (isSeparator)
    {
        idealWidth = 50;
        idealHeight = 9;
        return;
    }
    idealHeight = 24;
    idealWidth = juce::roundToInt(textWidth(getPopupMenuFont(), text)) + 70;
}

juce::Rectangle<int> LookAndFeel::getTooltipBounds(const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea)
{
    const auto font = label(15.0f);
    const int w = juce::roundToInt(textWidth(font, tipText)) + 20;
    const int h = 26;
    juce::Component* anchor = tooltipAnchor.getComponent();
    if (anchor == nullptr)
        anchor = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    auto* content = anchor;
    while (content != nullptr && content->getComponentID() != kContentId)
        content = content->getParentComponent();
    if (anchor != nullptr && content != nullptr && anchor != content && anchor->getWidth() < 400 && anchor->getHeight() < 200)
    {
        // above the control, so it never covers the value it describes
        const auto a = content->getLocalArea(anchor, anchor->getLocalBounds());
        int y = a.getY() - h - 4;
        if (y < parentArea.getY())
            y = a.getBottom() + 4;
        return juce::Rectangle<int>(a.getCentreX() - w / 2, y, w, h).constrainedWithin(parentArea);
    }
    int y = screenPos.y - h - 12;
    if (y < parentArea.getY())
        y = screenPos.y + 20;
    return juce::Rectangle<int>(screenPos.x - w / 2, y, w, h).constrainedWithin(parentArea);
}

void LookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto& t = theme::current();
    g.fillAll(t.tooltip);
    g.setColour(t.tooltipOutline);
    g.drawRect(0, 0, width, height, 1);
    g.setColour(t.tooltipInk);
    g.setFont(label(15.0f));
    g.drawText(text, juce::Rectangle<int>(0, 0, width, height).reduced(10, 0), juce::Justification::centredLeft, false);
}

juce::Font LookAndFeel::getAlertWindowTitleFont() { return display(15.0f, 0.04f); }
juce::Font LookAndFeel::getAlertWindowMessageFont() { return label(16.0f); }
juce::Font LookAndFeel::getAlertWindowFont() { return label(15.0f); }
juce::Font LookAndFeel::getTextButtonFont(juce::TextButton&, int) { return label(15.0f, true, 0.06f); }
juce::Font LookAndFeel::getComboBoxFont(juce::ComboBox&) { return label(16.0f); }
juce::Font LookAndFeel::getLabelFont(juce::Label&) { return label(16.0f); }

void LookAndFeel::drawCornerResizer(juce::Graphics& g, int w, int h, bool isMouseOver, bool isMouseDragging)
{
    g.setColour((isMouseOver || isMouseDragging) ? theme::current().ink : theme::current().secondary.withAlpha(0.5f));
    const float s = float(juce::jmin(w, h));
    for (float i = 0.35f; i < 1.0f; i += 0.3f)
        g.drawLine(float(w) - s * i, float(h), float(w), float(h) - s * i, 1.0f);
}
} // namespace ui
