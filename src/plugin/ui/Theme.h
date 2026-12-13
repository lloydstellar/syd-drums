// The look of the Club flyer direction (decision 18, docs/design/kit-page.html and
// channel-page.html): one flat sheet, red with white type by default, black or white by choice
// (decision 21), near-black only for the status strip, yellow only for clipping. Michroma for numerals, the preset name and the read-out; Barlow
// Condensed in capitals with a little extra tracking for labels and values (decision 9). The
// interface is drawn at a fixed design size of 1440 x 900 and scaled as a whole.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
constexpr int kDesignWidth = 1440, kDesignHeight = 900;

// the middle dot of the sketches (" · "), as UTF-8
inline const juce::String kDot { juce::CharPointer_UTF8("\xc2\xb7") };

// The colours of one theme (decision 21). The red theme is the Club flyer of decision 18; the
// black and white themes swap the ground and the ink and turn the reds into greys.
struct Palette
{
    juce::Colour ground;       // the sheet (brand red in the red theme)
    juce::Colour ink;          // type, knob arcs, active fills, rules (white in the red theme)
    juce::Colour secondary;    // labels, inactive outlines (pale red)
    juce::Colour mutedGround;  // a muted or silenced column or channel (deep red)
    juce::Colour mutedNumeral; // the numeral of a muted column
    juce::Colour hairline;     // 1 px dividers, ink at 35 %
    juce::Colour track;        // unfilled knob arcs and plot grid, ink at 22 %
    // the status strip
    juce::Colour strip, stripInk, stripSecondary, stripLine, stripRing, stripMuted, stripSelected;
    // popup menus and alert windows
    juce::Colour menu, menuInk, menuSecondary, menuLine, menuHighlight, menuMuted;
    juce::Colour tooltip, tooltipInk, tooltipOutline;
    juce::Colour clip, clipInk;          // the CLIP lamp, yellow in every theme
    juce::Colour fieldGround, fieldInk;  // text fields and lists in alert windows
};

namespace theme
{
enum class Id
{
    red = 0,
    black,
    white
};
constexpr int kCount = 3;

// The colours in use. Message thread. Other parts of the interface (the preset browser) read
// their colours here, so they follow the theme.
const Palette& current();
Id currentId();
const Palette& palette(Id id);

// Switches the theme of this plugin binary and tells every listener (the open editors).
void set(Id id);

juce::String key(Id id);                         // "red", "black", "white" (Interface.settings)
Id fromKey(const juce::String& key, Id fallback = Id::red);
juce::String name(Id id);                        // "Red theme", for tooltips

struct Listener
{
    virtual ~Listener() = default;
    virtual void themeChanged() = 0;
};
void addListener(Listener* l);
void removeListener(Listener* l);

namespace detail
{
extern Palette live;
}
} // namespace theme

// The names from before the themes, bound to the colours in use (red = ground, white = ink, pale
// = secondary, deep = muted ground, ink = status strip, yellow = clip). New code reads
// theme::current() instead.
namespace colour
{
inline const juce::Colour& red = theme::detail::live.ground;
inline const juce::Colour& deep = theme::detail::live.mutedGround;
inline const juce::Colour& ink = theme::detail::live.strip;
inline const juce::Colour& white = theme::detail::live.ink;
inline const juce::Colour& pale = theme::detail::live.secondary;
inline const juce::Colour& yellow = theme::detail::live.clip;
inline const juce::Colour& inkLine = theme::detail::live.stripLine;
inline const juce::Colour& inkRing = theme::detail::live.stripRing;
inline const juce::Colour& inkMuted = theme::detail::live.stripMuted;
inline const juce::Colour& inkSelected = theme::detail::live.stripSelected;
inline const juce::Colour& mutedNumeral = theme::detail::live.mutedNumeral;
inline const juce::Colour& hairline = theme::detail::live.hairline;
inline const juce::Colour& track = theme::detail::live.track;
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

// The logo (assets/brand/syd-drums-logo.png, white type on brand red) as a mask, filled with the
// theme's ink on the theme's ground; downscaled once for the size it is drawn at.
void drawLogo(juce::Graphics& g, juce::Rectangle<float> area);

// The previous/next arrows of the sketch.
void drawChevron(juce::Graphics& g, juce::Rectangle<float> area, bool right, juce::Colour c);

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void applyTheme(); // takes the JUCE colours from theme::current()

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
