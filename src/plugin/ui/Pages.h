// The parts of the window, laid out at the design size of the sketches
// (docs/design/kit-page.html and channel-page.html): the black status strip, the header with the
// logo, preset browser and page switch, the KIT page and the channel pages.
#pragma once

#include "Controls.h"
#include "Drawings.h"

#include <array>
#include <memory>
#include <vector>

namespace ui
{
// What the pages ask of the editor.
struct Actions
{
    std::function<int()> page; // 0 = KIT, 1..6 = channel
    std::function<void(int)> selectPage;
    std::function<void(juce::Component*)> mainMenu, presetMenu;
    std::function<void(int)> stepPreset;
    std::function<juce::String()> presetName, presetPosition;
    std::function<bool()> presetChanged;
    std::function<void()> saveKit, saveSound, randomKit, beginPresetDrag, endPresetDrag;
    std::function<void(int)> randomChannel, copyChannel, pasteChannel;
    std::function<void(int, juce::Component*)> channelPresetMenu, channelMenu;
    std::function<juce::String()> updateVersion;
    std::function<void()> openUpdate;
    std::function<void(theme::Id)> selectTheme; // decision 21
};

// The last touched parameter, large (decision 15).
class Readout final : public juce::Component
{
public:
    explicit Readout(Context& ctx) : ctx_(ctx) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics&) override;
    void refresh();

private:
    Context& ctx_;
    juce::String shown_;
};

// The master effects in the side column (decision 23): Compressor, Drive, Crunch and Transients
// on the main output, in signal order as two rows of two knobs, under a hairline and a caption
// in the read-out's style, and under them the KEEP MASTER FX switch (decision 24). The same on
// every page.
class MasterPanel final : public juce::Component
{
public:
    explicit MasterPanel(Context& ctx);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh(); // the caption is set in the ink while any effect is on
    static constexpr int kWidth = 204, kHeight = 234;

private:
    bool anyOn() const;
    Context& ctx_;
    std::vector<std::unique_ptr<Knob>> knobs_;
    SlideSwitch keep_;
    bool shownOn_ = false;
};

class StatusStrip final : public juce::Component, public juce::TooltipClient
{
public:
    StatusStrip(Context& ctx, Actions& actions);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    void tick(); // from the editor's timer: hit lights, meters, clip

    // for the snapshot tool
    void setDemo(int ch, bool lit, float meter);

private:
    juce::Rectangle<float> cell(int i) const; // i = 0..5 channel cells
    juce::Rectangle<float> light(int i) const;
    juce::Rectangle<float> menuArea() const, updateArea() const, clipArea() const;
    Context& ctx_;
    Actions& actions_;
    ValueText master_;
    std::array<uint32_t, 6> hits_ {};
    std::array<float, 6> meter_ {};
    float mainMeter_ = 0;
    double clipUntil_ = 0;
    juce::Point<float> mouse_;

    // what the strip shows, so tick() repaints only when something changed
    struct Shown
    {
        std::array<bool, 6> lit {}, muted {};
        std::array<juce::String, 6> tag;
        std::array<float, 6> meter {};
        float mainMeter = 0;
        bool clip = false;
        int page = -1;
        bool operator==(const Shown&) const = default;
    } shown_;
};

class Header final : public juce::Component, public juce::TooltipClient
{
public:
    Header(Context& ctx, Actions& actions);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    juce::String getTooltip() override;
    void refresh();
    bool kitPage = true; // the KIT page has the taller header of the sketch

private:
    juce::Rectangle<float> prevArea() const, nextArea() const, nameArea() const, navArea() const, navTab(int i) const;
    // the two theme squares at the right end, above the page switch: the themes not in use
    juce::Rectangle<float> themeSquare(int i) const;
    theme::Id themeOf(int i) const;
    float nameSize() const { return kitPage ? 30.0f : 26.0f; }
    Context& ctx_;
    Actions& actions_;
    juce::String shownName_, shownPos_;
    bool shownChanged_ = false;
    int shownPage_ = -1;
    float dragStart_ = 0;
    bool dragging_ = false, pressOnName_ = false;
    float wheelAccum_ = 0;
};

// The in-place entry for a channel name (decision 19): opened by a double-click on the name or
// "Rename channel" in the channel menu. Enter keeps the text, Escape cancels, an empty text
// clears the name; each rename is one undo step.
class NameEntry
{
public:
    void open(juce::Component& parent, juce::Rectangle<int> area, float fontPx, Context& ctx, int ch);
    bool isOpen() const { return editor_ != nullptr && editor_->isVisible(); }

private:
    std::unique_ptr<juce::TextEditor> editor_;
};

class KitColumn final : public juce::Component, public juce::TooltipClient
{
public:
    KitColumn(Context& ctx, Actions& actions, int ch);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    void refresh();
    void startRename();

private:
    juce::Rectangle<float> nameArea() const; // the channel name (or wave) in the head row
    Context& ctx_;
    Actions& actions_;
    const int ch_;
    NameEntry entry_;
    int clickToken_ = 0; // a click on the name opens the channel only when no double-click follows
    ToggleBox mute_, solo_, group_;
    std::vector<std::unique_ptr<Knob>> knobs_;
    ValueText level_, pan_;
    LevelBar bar_;
    bool shownMuted_ = false, shownLit_ = false;
    juce::String shownName_, shownNote_;
};

class KitPage final : public juce::Component
{
public:
    KitPage(Context& ctx, Actions& actions);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();
    void startRename(int ch);

private:
    Context& ctx_;
    Actions& actions_;
    ActionText save_, random_, undo_, redo_;
    ToggleBox sync_;
    ValueText division_, tempo_;
    SetupRow midiIn_;
    MasterPanel master_;
    Readout readout_;
    std::vector<std::unique_ptr<KitColumn>> columns_;
};

// A list choice set as segments under a label, in a knob's slot.
class LabelledSegments final : public juce::Component
{
public:
    LabelledSegments(Context& ctx, int ch, int target, std::vector<Segments::Seg> segs, juce::String label, bool labelOnTop);
    void paint(juce::Graphics&) override;
    void resized() override;
    Segments segments;
    juce::String label;
    bool labelOnTop;
    float labelSize = 12.0f;
};

class ChannelPage final : public juce::Component, public juce::TooltipClient
{
public:
    ChannelPage(Context& ctx, Actions& actions, int ch);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    void refresh();
    void startRename();

private:
    juce::Rectangle<float> nameArea() const { return { 28.0f, 136.0f, 204.0f, 26.0f }; }
    Knob& knob(int target, float diameter = 54.0f);
    void block(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, const juce::String& note) const;

    Context& ctx_;
    Actions& actions_;
    const int ch_;
    std::unique_ptr<ToggleBox> mute_, solo_;
    std::vector<std::unique_ptr<SetupRow>> setup_;
    std::unique_ptr<ActionText> learn_;
    ActionText save_, presets_, random_, copy_, paste_, undo_, redo_; // save_: Syd Drums Single
    MasterPanel master_;
    Readout readout_;
    WaveSelector wave_;
    std::vector<std::unique_ptr<Knob>> knobs_;
    std::vector<std::unique_ptr<LabelledSegments>> segs_;
    std::unique_ptr<Segments> filter_, dist_;
    // the global echo settings, the same controls as the KIT page's ECHO row (decision 17)
    ToggleBox echoSync_;
    ValueText echoDivision_, echoTempo_;
    ToneEnvelopeView tone_;
    NoiseEnvelopeView noise_;
    FilterCurveView filterCurve_;
    NameEntry entry_;
    bool shownMuted_ = false, shownLit_ = false;
    juce::String shownName_;
};

class LinkText final : public juce::Component
{
public:
    LinkText();
    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
};
} // namespace ui
