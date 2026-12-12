#include "Theme.h"

#include "SydUiData.h"

#include <map>

namespace ui
{
namespace
{
juce::Typeface::Ptr load(const char* data, int size) { return juce::Typeface::createSystemTypefaceFor(data, size_t(size)); }

struct Faces
{
    juce::Typeface::Ptr michroma = load(SydUiData::MichromaRegular_ttf, SydUiData::MichromaRegular_ttfSize);
    juce::Typeface::Ptr medium = load(SydUiData::BarlowCondensedMedium_ttf, SydUiData::BarlowCondensedMedium_ttfSize);
    juce::Typeface::Ptr semiBold = load(SydUiData::BarlowCondensedSemiBold_ttf, SydUiData::BarlowCondensedSemiBold_ttfSize);

    static Faces& get()
    {
        static Faces faces;
        return faces;
    }
};
} // namespace

juce::Font display(float px, float tracking)
{
    return juce::Font(juce::FontOptions(Faces::get().michroma).withPointHeight(px).withKerningFactor(tracking));
}

juce::Font label(float px, bool semiBold, float tracking)
{
    auto& f = Faces::get();
    return juce::Font(juce::FontOptions(semiBold ? f.semiBold : f.medium)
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
    static const juce::Image source = juce::ImageCache::getFromMemory(SydUiData::syddrumslogo_png, SydUiData::syddrumslogo_pngSize);
    static juce::Image scaled;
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
    g.drawImage(scaled, area);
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
LookAndFeel::LookAndFeel()
{
    using namespace colour;
    setColour(juce::PopupMenu::backgroundColourId, ink);
    setColour(juce::PopupMenu::textColourId, white);
    setColour(juce::PopupMenu::headerTextColourId, pale);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, red);
    setColour(juce::PopupMenu::highlightedTextColourId, white);
    setColour(juce::TooltipWindow::backgroundColourId, deep);
    setColour(juce::TooltipWindow::textColourId, white);
    setColour(juce::TooltipWindow::outlineColourId, deep);
    setColour(juce::TextEditor::backgroundColourId, white);
    setColour(juce::TextEditor::textColourId, red);
    setColour(juce::TextEditor::highlightColourId, pale);
    setColour(juce::TextEditor::highlightedTextColourId, red);
    setColour(juce::TextEditor::outlineColourId, white);
    setColour(juce::TextEditor::focusedOutlineColourId, white);
    setColour(juce::CaretComponent::caretColourId, red);
    setColour(juce::AlertWindow::backgroundColourId, ink);
    setColour(juce::AlertWindow::textColourId, white);
    setColour(juce::AlertWindow::outlineColourId, red);
    setColour(juce::TextButton::buttonColourId, red);
    setColour(juce::TextButton::buttonOnColourId, white);
    setColour(juce::TextButton::textColourOffId, white);
    setColour(juce::TextButton::textColourOnId, red);
    setColour(juce::ComboBox::backgroundColourId, white);
    setColour(juce::ComboBox::textColourId, red);
    setColour(juce::ComboBox::outlineColourId, white);
    setColour(juce::ComboBox::arrowColourId, red);
    setColour(juce::Label::textColourId, white);
    setColour(juce::ResizableWindow::backgroundColourId, red);
}

juce::Font LookAndFeel::getPopupMenuFont() { return label(16.0f); }

void LookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(colour::ink);
    g.setColour(colour::inkLine);
    g.drawRect(0, 0, width, height, 1);
}

void LookAndFeel::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                    bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                    const juce::String& shortcutKeyText, const juce::Drawable*, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour(colour::inkLine);
        g.fillRect(area.reduced(8, 0).withHeight(1).withY(area.getCentreY()));
        return;
    }
    auto r = area.toFloat();
    if (isHighlighted && isActive)
    {
        g.setColour(colour::red);
        g.fillRect(r);
    }
    auto c = textColour != nullptr ? *textColour : colour::white;
    if (!isActive)
        c = colour::inkMuted;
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
        g.setColour(colour::pale);
        g.drawText(shortcutKeyText, r.removeFromRight(80.0f), juce::Justification::centredRight);
        g.setColour(c);
    }
    g.drawText(text, r, juce::Justification::centredLeft, true);
}

void LookAndFeel::drawPopupMenuSectionHeader(juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& sectionName)
{
    g.setColour(colour::pale);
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
    g.fillAll(colour::deep);
    g.setColour(colour::white);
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
    g.setColour((isMouseOver || isMouseDragging) ? colour::white : colour::pale.withAlpha(0.5f));
    const float s = float(juce::jmin(w, h));
    for (float i = 0.35f; i < 1.0f; i += 0.3f)
        g.drawLine(float(w) - s * i, float(h), float(w), float(h) - s * i, 1.0f);
}
} // namespace ui
