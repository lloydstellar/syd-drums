// Controls of the interface. Every control that drives a host parameter is a ParamControl and
// follows decision 14: vertical drag and the mouse wheel change the value (Shift for fine
// steps), double-click or Ctrl/Cmd-click resets it, a click on the value lets you type one (or
// opens the full list for stepped choices), right-click opens a menu with reset, copy and paste
// and the host's own entries, and hovering shows the full name, value and unit. Every change
// sends begin and end gestures to the host and becomes one undo step.
#pragma once

#include "PluginProcessor.h"
#include "Theme.h"

#include <array>
#include <functional>
#include <map>
#include <vector>

namespace ui
{
class ParamControl;
class HitAnalyser;

// What the controls share: the processor, the editor (for the host context menu) and the last
// touched parameter for the read-out.
class Context
{
public:
    Context(PluginProcessor& p, juce::AudioProcessorEditor& e) : proc(p), editor(e) {}

    // ch: 0..5 for a channel parameter, -1 for a global one. nullptr if the plugin doesn't have it
    // (Mute and Solo in Syd Drums Single).
    juce::RangedAudioParameter* param(int ch, int target) const;
    int value(int ch, int target) const;
    static int value(const juce::RangedAudioParameter* p);

    bool muted(int ch) const;            // Mute on, or another channel soloed
    juce::Colour ground(int ch) const;   // the theme's ground, or its muted ground for a muted channel

    void touched(juce::RangedAudioParameter* p, int ch, int target);

    // hit lights: until when (Time::getMillisecondCounterHiRes) channel ch shows a hit
    std::array<double, 6> hitFlashUntil {};
    bool hitLit(int ch) const
    {
        return ch >= 0 && ch < 6 && juce::Time::getMillisecondCounterHiRes() < hitFlashUntil[size_t(ch)];
    }
    // a channel's tag: MUTED, SOLO, SILENT (silenced by another channel's solo) or empty
    juce::String tag(int ch) const;
    juce::RangedAudioParameter* lastTouched = nullptr;
    int lastChannel = -1, lastTarget = -1;

    std::vector<ParamControl*> controls; // every live control, polled by the editor's timer
    HitAnalyser* analyser = nullptr;     // renders hits for the level drawings (Drawings.h)

    PluginProcessor& proc;
    juce::AudioProcessorEditor& editor;

private:
    mutable std::map<int, juce::RangedAudioParameter*> cache_;
};

// Base: parameter binding, mouse handling, menus, typing, tooltip.
class ParamControl : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    ParamControl(Context& ctx, int ch, int target);
    ~ParamControl() override;

    int value() const;
    int maxValue() const;
    int defaultValue() const;
    bool isList() const;
    int channel() const { return ch_; }
    int target() const { return target_; }
    juce::RangedAudioParameter* parameter() const { return param_; }

    // a change with begin and end gestures and one undo step
    void change(int v);

    // the label shown; set labelFn for labels that follow the wave
    juce::String label;
    std::function<juce::String()> labelFn;
    std::function<bool()> usedFn; // false: greyed out
    juce::String currentLabel() const { return labelFn ? labelFn() : label; }
    bool used() const { return usedFn ? usedFn() : true; }

    virtual juce::String valueText() const; // as shown on the control
    juce::String fullValueText() const;     // tooltip and read-out
    juce::String getTooltip() override;

    // polled: repaints when the value, label or ground changed
    void refresh();

    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void showMenu();
    void setHover(bool h)
    {
        hover_ = h;
        repaint();
    }
    void openTextEntry();
    void openList();

protected:
    // where a click types a value (number controls) or opens the list (stepped choices)
    virtual juce::Rectangle<int> valueArea() const { return getLocalBounds(); }
    // a click that is not a drag; return true when handled (segments, toggles)
    virtual bool clicked(const juce::MouseEvent&) { return false; }
    virtual bool resetsOnDoubleClick() const { return true; }
    virtual bool horizontalDrag() const { return false; }
    // the values offered by the full list (default: all)
    virtual void fillList(juce::PopupMenu& menu);

    juce::Colour ground() const { return ctx_.ground(ch_); }
    juce::Colour ink(juce::Colour c) const { return used() ? c : c.withMultipliedAlpha(0.35f); }

    Context& ctx_;
    const int ch_, target_;
    juce::RangedAudioParameter* param_;
    bool hover_ = false;

private:
    void timerCallback() override;
    void beginGesture();
    void endGesture();
    void setNow(int v);
    void reset();

    int shownValue_ = -1;
    juce::String shownLabel_;
    bool shownUsed_ = true;
    juce::Colour shownGround_;

    bool gesture_ = false, wheelGesture_ = false, dragging_ = false, clickPending_ = false;
    float dragStart_ = 0, dragAnchorValue_ = 0;
    bool dragFine_ = false;
    float wheelAccum_ = 0;
    juce::Point<int> clickPos_;
    int clickToken_ = 0;
    std::unique_ptr<juce::TextEditor> entry_;
};

// A thin arc in the ink on the ground (decision 18), label below, value under it.
class Knob : public ParamControl
{
public:
    Knob(Context& ctx, int ch, int target, float diameter = 54.0f);
    void paint(juce::Graphics&) override;
    bool bipolar = false;    // the arc grows from the top
    float diameter;
    static constexpr int kLabelGap = 4;
    // type scale: 12 / 14 in the dense TONE and NOISE rows, 14 / 16 where there is room
    float labelSize = 12.0f, valueSize = 14.0f;
    // the unit of the value ("Hz", "ms") always at a smaller size on the same baseline, so a narrow
    // column keeps it (the KIT pitch knobs)
    bool compactUnit = false;
    void setLarge()
    {
        labelSize = 14.0f;
        valueSize = 16.0f;
    }
    int preferredHeight() const { return int(diameter + float(kLabelGap) + labelSize + valueSize + 9.0f); }

protected:
    juce::Rectangle<int> valueArea() const override;
    bool clicked(const juce::MouseEvent&) override;
};

// A row of boxes, one per value (or per group of values, which opens a list).
class Segments : public ParamControl
{
public:
    struct Seg
    {
        juce::String text;
        int first, last;
    };
    Segments(Context& ctx, int ch, int target, std::vector<Seg> segs);
    void paint(juce::Graphics&) override;
    int preferredWidth() const;
    static constexpr int kHeight = 24;
    float fontSize = 13.0f;
    void setPadding(float horizontal); // inside each box, both sides together (default 18)

protected:
    bool clicked(const juce::MouseEvent&) override;
    void fillList(juce::PopupMenu&) override;

private:
    juce::Rectangle<float> segBounds(int i) const;
    std::vector<Seg> segs_;
    std::vector<float> widths_;
    float padding_ = 18.0f;
    int listSeg_ = -1;
};

// A small box that is on (ink fill) or off (outline): Mute, Solo, Sync, Mute Group.
class ToggleBox : public ParamControl
{
public:
    ToggleBox(Context& ctx, int ch, int target, juce::String text);
    void paint(juce::Graphics&) override;
    juce::String text;
    float fontSize = 14.0f;
    int preferredWidth() const;

protected:
    bool clicked(const juce::MouseEvent&) override;
    bool resetsOnDoubleClick() const override { return false; }
};

// The wave box of the TONE section: code, full name and position in the list.
class WaveSelector : public ParamControl
{
public:
    WaveSelector(Context& ctx, int ch);
    void paint(juce::Graphics&) override;

protected:
    void fillList(juce::PopupMenu&) override;
};

// A value as plain text, optionally with a label before it: master level, echo settings, pan.
class ValueText : public ParamControl
{
public:
    ValueText(Context& ctx, int ch, int target, juce::String prefix = {});
    void paint(juce::Graphics&) override;
    juce::String prefix;
    float fontSize = 14.0f;
    // theme colours (members of Palette), so the text follows a theme switch
    juce::Colour Palette::*colour = &Palette::ink;
    juce::Colour Palette::*prefixColour = &Palette::secondary;
    juce::Colour Palette::*hoverColour = &Palette::ink;
    juce::Justification just = juce::Justification::centredLeft;
    bool semiBold = false;
    std::function<juce::String(int)> textFn;
    juce::String valueText() const override;
};

// The level bar of a KIT column; drag sideways or up and down.
class LevelBar : public ParamControl
{
public:
    LevelBar(Context& ctx, int ch);
    void paint(juce::Graphics&) override;

protected:
    bool horizontalDrag() const override { return true; }
    juce::Rectangle<int> valueArea() const override { return {}; } // the level number next to it takes typing
};

// A small tag in the sketch's style: filled with the ink (MUTED, SOLO) or outlined (SILENT). The
// text of a filled tag takes the ground colour; fill and outline default to the sheet's.
float tagWidth(const juce::String& text);
void drawTag(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour ground, bool filled,
             juce::Colour Palette::*fill = &Palette::ink, juce::Colour Palette::*outline = &Palette::secondary);

// A text button in the sketch's style: capitals in the secondary colour, the ink on hover.
class ActionText : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ActionText(juce::String text, std::function<void()> onClick = {});
    void paint(juce::Graphics&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseUp(const juce::MouseEvent&) override;
    void refresh(); // repaints when enabledFn's answer changed
    juce::String text;
    std::function<void()> onClick;
    std::function<bool()> enabledFn;
    float fontSize = 14.0f;
    bool semiBold = false;
    juce::Colour Palette::*colour = &Palette::secondary; // a theme colour
    juce::Justification just = juce::Justification::centredLeft;
    int preferredWidth() const;

private:
    int shownEnabled_ = -1;
};

// A setting that is not a host parameter as a label with a slide switch at the right (KEEP MASTER
// FX, decision 24). A click anywhere on the row flips it.
class SlideSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SlideSwitch(juce::String text, std::function<bool()> get, std::function<void(bool)> set);
    void paint(juce::Graphics&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseUp(const juce::MouseEvent&) override;
    void refresh(); // repaints when the setting changed elsewhere (a restored state)
    juce::String text;
    float fontSize = 12.0f;

private:
    std::function<bool()> get_;
    std::function<void(bool)> set_;
    int shown_ = -1;
};

// One row of the channel setup (not host parameters): label left, value right. Drag and wheel
// step, a click opens the list, double-click resets.
class SetupRow : public juce::Component, public juce::TooltipClient
{
public:
    SetupRow(juce::String label, juce::String tooltip, std::function<int()> get, std::function<void(int)> set,
             std::function<juce::String(int)> text, int lo, int hi, int def);
    void paint(juce::Graphics&) override;
    juce::String getTooltip() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void refresh();

    juce::String label, tooltip;
    std::function<int()> get;
    std::function<void(int)> set;
    std::function<juce::String(int)> text;
    std::function<void(juce::PopupMenu&)> extraMenu; // added to the list (MIDI learn)
    std::function<bool()> visibleFn;
    int lo, hi, def;

private:
    void step(int delta);
    int shown_ = -1;
    juce::String shownText_;
    float dragStart_ = 0;
    int dragAnchor_ = 0;
    bool dragging_ = false;
    int clickToken_ = 0;
};
} // namespace ui
