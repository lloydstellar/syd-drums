// The look of the Club flyer direction (decision 18, docs/design/kit-page.html and
// channel-page.html): one flat red sheet, white type, near-black only for the status strip,
// yellow only for clipping. Michroma for numerals, the preset name and the read-out; Barlow
// Condensed in capitals with a little extra tracking for labels and values (decision 9). The
// interface is drawn at a fixed design size of 1440 x 900 and scaled as a whole.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
constexpr int kDesignWidth = 1440, kDesignHeight = 900;

// the middle dot of the sketches (" · "), as UTF-8
inline const juce::String kDot { juce::CharPointer_UTF8("\xc2\xb7") };

namespace colour
{
inline const juce::Colour red { 0xffb9031a };     // the ground (decision 9)
inline const juce::Colour deep { 0xff8e0214 };    // muted columns and channels
inline const juce::Colour ink { 0xff140a0b };     // status strip
inline const juce::Colour white { 0xffffffff };
inline const juce::Colour pale { 0xfff6c7cd };    // secondary labels
inline const juce::Colour yellow { 0xffffd84d };  // clipping only
inline const juce::Colour inkLine { 0xff3a2023 }; // dividers and meter tracks in the strip
inline const juce::Colour inkRing { 0xff6e3238 }; // unlit hit light
inline const juce::Colour inkMuted { 0xff8a5a5f };
inline const juce::Colour inkSelected { 0xff2a1416 };
inline const juce::Colour mutedNumeral { 0xffd98a94 };
inline const juce::Colour hairline = white.withAlpha(0.35f);
inline const juce::Colour track = white.withAlpha(0.22f);
} // namespace colour

// Michroma at a CSS pixel size, with tracking in em.
juce::Font display(float px, float tracking = 0.0f);
// Barlow Condensed Medium (or SemiBold) at a CSS pixel size, tracking +0.045 em by default,
// fixed-width digits.
juce::Font label(float px, bool semiBold = false, float tracking = 0.045f);

float textWidth(const juce::Font& font, const juce::String& text);

// Text drawn on one line, scaled down horizontally (to 80 % at most) when it doesn't fit.
void drawText(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, const juce::Font& font,
              juce::Justification just = juce::Justification::centredLeft);

// The logo (assets/brand/syd-drums-logo.png), downscaled once for the size it is drawn at.
void drawLogo(juce::Graphics& g, juce::Rectangle<float> area);

// The previous/next arrows of the sketch.
void drawChevron(juce::Graphics& g, juce::Rectangle<float> area, bool right, juce::Colour c);

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();

    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;
    void drawPopupMenuItem(juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                           bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                           const juce::String& shortcutKeyText, const juce::Drawable* icon,
                           const juce::Colour* textColour) override;
    void drawPopupMenuSectionHeader(juce::Graphics&, const juce::Rectangle<int>& area, const juce::String& sectionName) override;
    void getIdealPopupMenuItemSize(const juce::String& text, bool isSeparator, int standardMenuItemHeight, int& idealWidth,
                                   int& idealHeight) override;

    // The tooltip sits above the hovered control. The window's content carries this component ID;
    // tooltipAnchor overrides the control under the mouse (for the snapshot tool).
    static constexpr const char* kContentId = "syd-content";
    static inline juce::Component::SafePointer<juce::Component> tooltipAnchor;
    juce::Rectangle<int> getTooltipBounds(const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawTooltip(juce::Graphics&, const juce::String& text, int width, int height) override;

    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getLabelFont(juce::Label&) override;
    void drawCornerResizer(juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;
};
} // namespace ui
