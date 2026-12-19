#include "Controls.h"

#include "ParamSpec.h"
#include "UiText.h"

#include <map>

namespace ui
{
namespace
{
using P = syd::Param;
using syd::host::ParamDef;

const ParamDef* findDef(int target, bool& global)
{
    for (const auto& d : syd::host::globalParams())
        if (d.target == target)
        {
            global = true;
            return &d;
        }
    for (const auto& d : syd::host::masterParams())
        if (d.target == target)
        {
            global = true;
            return &d;
        }
    for (const auto& d : syd::host::channelParams())
        if (d.target == target)
        {
            global = false;
            return &d;
        }
    return nullptr;
}

void showPopup(juce::PopupMenu& menu, juce::Component* target, std::function<void(int)> callback = {})
{
    menu.setLookAndFeel(&target->getLookAndFeel());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target).withMinimumWidth(120),
                       [cb = std::move(callback)](int r)
                       {
                           if (cb)
                               cb(r);
                       });
}
} // namespace

//==============================================================================
juce::RangedAudioParameter* Context::param(int ch, int target) const
{
    const int key = (ch + 1) * 1000 + target;
    if (const auto it = cache_.find(key); it != cache_.end())
        return it->second;
    bool global = false;
    const auto* def = findDef(target, global);
    juce::RangedAudioParameter* p = nullptr;
    if (def != nullptr)
        p = proc.params.getParameter(PluginProcessor::paramId(global ? -1 : ch, *def));
    cache_[key] = p;
    return p;
}

int Context::value(const juce::RangedAudioParameter* p)
{
    return p == nullptr ? 0 : juce::roundToInt(p->convertFrom0to1(p->getValue()));
}

int Context::value(int ch, int target) const { return value(param(ch, target)); }

bool Context::muted(int ch) const
{
    if (PluginProcessor::kSingle || ch < 0)
        return false;
    if (value(ch, syd::host::kMute) != 0)
        return true;
    bool anySolo = false;
    for (int c = 0; c < PluginProcessor::kChannels; ++c)
        anySolo = anySolo || value(c, syd::host::kSolo) != 0;
    return anySolo && value(ch, syd::host::kSolo) == 0;
}

juce::String Context::tag(int ch) const
{
    if (PluginProcessor::kSingle || ch < 0)
        return {};
    if (value(ch, syd::host::kMute) != 0)
        return "MUTED";
    if (value(ch, syd::host::kSolo) != 0)
        return "SOLO";
    return muted(ch) ? "SILENT" : juce::String();
}

juce::Colour Context::ground(int ch) const { return muted(ch) ? theme::current().mutedGround : theme::current().ground; }

void Context::touched(juce::RangedAudioParameter* p, int ch, int target)
{
    lastTouched = p;
    lastChannel = ch;
    lastTarget = target;
}

//==============================================================================
ParamControl::ParamControl(Context& ctx, int ch, int target) : ctx_(ctx), ch_(ch), target_(target), param_(ctx.param(ch, target))
{
    jassert(param_ != nullptr);
    ctx_.controls.push_back(this);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

ParamControl::~ParamControl()
{
    if (gesture_)
        endGesture();
    std::erase(ctx_.controls, this);
}

int ParamControl::value() const { return Context::value(param_); }
int ParamControl::maxValue() const { return juce::roundToInt(param_->getNormalisableRange().end); }
int ParamControl::defaultValue() const { return juce::roundToInt(param_->convertFrom0to1(param_->getDefaultValue())); }
bool ParamControl::isList() const { return dynamic_cast<juce::AudioParameterChoice*>(param_) != nullptr; }

juce::String ParamControl::valueText() const
{
    const int v = value();
    return uitext::shortValue(target_, v, param_->getText(param_->convertTo0to1(float(v)), 64));
}

juce::String ParamControl::fullValueText() const
{
    const int v = value();
    return uitext::fullValue(target_, v, param_->getText(param_->convertTo0to1(float(v)), 64));
}

juce::String ParamControl::getTooltip()
{
    auto tip = param_->getName(128) + ": " + fullValueText();
    if (!used())
        tip << " (not used by this wave)";
    return tip;
}

void ParamControl::refresh()
{
    const int v = value();
    const auto l = currentLabel();
    const bool u = used();
    const auto gr = ground();
    if (v != shownValue_ || l != shownLabel_ || u != shownUsed_ || gr != shownGround_)
    {
        shownValue_ = v;
        shownLabel_ = l;
        shownUsed_ = u;
        shownGround_ = gr;
        repaint();
    }
}

void ParamControl::beginGesture()
{
    if (gesture_)
        return;
    gesture_ = true;
    param_->beginChangeGesture();
    ctx_.proc.beginEdit();
}

void ParamControl::endGesture()
{
    if (!gesture_)
        return;
    gesture_ = false;
    param_->endChangeGesture();
    ctx_.proc.endEdit();
}

void ParamControl::setNow(int v)
{
    v = juce::jlimit(0, maxValue(), v);
    if (v != value())
        param_->setValueNotifyingHost(param_->convertTo0to1(float(v)));
    ctx_.touched(param_, ch_, target_);
    refresh();
}

void ParamControl::change(int v)
{
    const bool open = gesture_;
    if (!open)
        beginGesture();
    setNow(v);
    if (!open)
        endGesture();
}

void ParamControl::reset() { change(defaultValue()); }

void ParamControl::mouseEnter(const juce::MouseEvent&)
{
    hover_ = true;
    repaint();
}

void ParamControl::mouseExit(const juce::MouseEvent&)
{
    hover_ = false;
    repaint();
}

void ParamControl::mouseDown(const juce::MouseEvent& e)
{
    clickPending_ = false;
    dragging_ = false;
    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }
    if (e.mods.isCommandDown())
    {
        reset();
        return;
    }
    clickPending_ = true;
    clickPos_ = e.getPosition();
    dragStart_ = 0;
    dragAnchorValue_ = float(value());
    dragFine_ = e.mods.isShiftDown();
}

void ParamControl::mouseDrag(const juce::MouseEvent& e)
{
    if (!clickPending_ && !dragging_)
        return;
    const auto off = e.getOffsetFromDragStart();
    float d = horizontalDrag() ? float(off.x - off.y) : float(-off.y);
    if (!dragging_)
    {
        if (std::abs(d) < 3.0f)
            return;
        dragging_ = true;
        clickPending_ = false;
        beginGesture();
    }
    if (e.mods.isShiftDown() != dragFine_)
    {
        dragFine_ = e.mods.isShiftDown();
        dragAnchorValue_ = float(value());
        dragStart_ = d;
    }
    d -= dragStart_;
    float steps;
    if (isList())
        steps = d / (dragFine_ ? 28.0f : 14.0f);
    else
        steps = d * float(maxValue()) / (dragFine_ ? 1000.0f : 250.0f);
    setNow(juce::roundToInt(dragAnchorValue_ + steps));
}

void ParamControl::mouseUp(const juce::MouseEvent& e)
{
    if (dragging_)
    {
        dragging_ = false;
        endGesture();
        return;
    }
    if (!clickPending_)
        return;
    clickPending_ = false;
    if (clicked(e))
        return;
    if (e.getNumberOfClicks() > 1)
        return;
    const bool list = isList();
    if (!list && !valueArea().contains(e.getPosition()))
        return;
    // wait for a possible double-click (reset) before opening the list or the text entry
    juce::Component::SafePointer<ParamControl> safe(this);
    juce::Timer::callAfterDelay(juce::MouseEvent::getDoubleClickTimeout() + 20, [safe, list, n = ++clickToken_]
    {
        if (safe == nullptr || safe->clickToken_ != n)
            return;
        if (list)
            safe->openList();
        else
            safe->openTextEntry();
    });
}

void ParamControl::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || !resetsOnDoubleClick())
        return;
    ++clickToken_;
    reset();
}

void ParamControl::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (dragging_)
        return;
    float dy = std::abs(w.deltaY) >= std::abs(w.deltaX) ? w.deltaY : -w.deltaX;
    if (w.isReversed)
        dy = -dy;
    if (w.isSmooth)
        wheelAccum_ += dy * 12.0f;
    else
        wheelAccum_ += dy > 0 ? 1.0f : dy < 0 ? -1.0f : 0.0f;
    const int steps = int(wheelAccum_);
    if (steps == 0)
        return;
    wheelAccum_ -= float(steps);
    int stepSize = 1;
    if (!isList() && !e.mods.isShiftDown())
        stepSize = target_ == int(P::TonePitch) ? 2 : juce::jmax(1, juce::roundToInt(maxValue() / 50.0));
    if (!wheelGesture_)
    {
        wheelGesture_ = true;
        beginGesture();
    }
    setNow(value() + steps * stepSize);
    startTimer(500);
}

void ParamControl::timerCallback()
{
    stopTimer();
    if (wheelGesture_)
    {
        wheelGesture_ = false;
        endGesture();
    }
}

void ParamControl::showMenu()
{
    juce::Component::SafePointer<ParamControl> safe(this);
    juce::PopupMenu m;
    m.addSectionHeader(param_->getName(128));
    const auto def = param_->getText(param_->getDefaultValue(), 64);
    m.addItem("Reset to default (" + def + ")", [safe] { if (safe) safe->reset(); });
    if (isList())
        m.addItem("Choose from the list...", [safe] { if (safe) safe->openList(); });
    else
        m.addItem("Type a value...", [safe] { if (safe) safe->openTextEntry(); });
    m.addSeparator();
    m.addItem("Copy value", [safe] { if (safe) juce::SystemClipboard::copyTextToClipboard(safe->param_->getCurrentValueAsText()); });
    const auto clip = juce::SystemClipboard::getTextFromClipboard().trim();
    m.addItem("Paste value" + (clip.isNotEmpty() && clip.length() < 40 ? " (" + clip + ")" : juce::String()),
              clip.isNotEmpty() && clip.length() < 40, false, [safe, clip]
              {
                  if (safe)
                      safe->change(juce::roundToInt(safe->param_->convertFrom0to1(safe->param_->getValueForText(clip))));
              });
    if (auto* host = ctx_.editor.getHostContext())
        if (auto hostMenu = host->getContextMenuForParameter(param_))
        {
            const auto items = hostMenu->getEquivalentPopupMenu();
            if (items.getNumItems() > 0)
            {
                m.addSeparator();
                for (juce::PopupMenu::MenuItemIterator it(items); it.next();)
                    m.addItem(it.getItem());
            }
        }
    showPopup(m, this);
}

void ParamControl::openTextEntry()
{
    if (isList())
    {
        openList();
        return;
    }
    entry_ = std::make_unique<juce::TextEditor>();
    auto r = valueArea();
    r = r.withSizeKeepingCentre(juce::jmax(r.getWidth(), 76), juce::jmax(r.getHeight(), 22)).constrainedWithin(getLocalBounds().expanded(20));
    entry_->setBounds(r);
    entry_->setFont(ui::label(15.0f));
    entry_->setJustification(juce::Justification::centred);
    entry_->setIndents(2, 2);
    entry_->setBorder({ 1, 1, 1, 1 });
    entry_->setText(param_->getCurrentValueAsText(), false);
    entry_->selectAll();
    juce::Component::SafePointer<ParamControl> safe(this);
    auto close = [safe](bool commit)
    {
        if (safe == nullptr || safe->entry_ == nullptr)
            return;
        if (commit)
        {
            const auto t = safe->entry_->getText();
            safe->change(juce::roundToInt(safe->param_->convertFrom0to1(safe->param_->getValueForText(t))));
        }
        juce::MessageManager::callAsync([safe] { if (safe) safe->entry_.reset(); });
        safe->entry_->setVisible(false);
    };
    entry_->onReturnKey = [close] { close(true); };
    entry_->onEscapeKey = [close] { close(false); };
    entry_->onFocusLost = [close] { close(true); };
    addAndMakeVisible(*entry_);
    entry_->grabKeyboardFocus();
}

void ParamControl::fillList(juce::PopupMenu& m)
{
    const int cur = value();
    for (int v = 0; v <= maxValue(); ++v)
        m.addItem(v + 1, uitext::fullValue(target_, v, param_->getText(param_->convertTo0to1(float(v)), 64)), true, v == cur);
}

void ParamControl::openList()
{
    juce::PopupMenu m;
    fillList(m);
    juce::Component::SafePointer<ParamControl> safe(this);
    showPopup(m, this, [safe](int r)
    {
        if (safe != nullptr && r > 0)
            safe->change(r - 1);
    });
}

//==============================================================================
Knob::Knob(Context& ctx, int ch, int target, float d) : ParamControl(ctx, ch, target), diameter(d)
{
    const auto* def = [&]
    {
        bool g = false;
        return findDef(target, g);
    }();
    if (def != nullptr)
        label = juce::String(def->label.data(), def->label.size());
}

juce::Rectangle<int> Knob::valueArea() const
{
    return { 0, int(diameter + float(kLabelGap) + labelSize + 3.0f), getWidth(), int(valueSize + 6.0f) };
}

float tagWidth(const juce::String& text) { return std::ceil(textWidth(ui::label(11.5f, true, 0.08f), text)) + 12.0f; }

void drawTag(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour ground, bool filled,
             juce::Colour Palette::*fill, juce::Colour Palette::*outline)
{
    if (filled)
    {
        g.setColour(theme::current().*fill);
        g.fillRect(r);
        g.setColour(ground);
    }
    else
    {
        g.setColour(theme::current().*outline);
        g.drawRect(r, 1.0f);
    }
    drawText(g, text, r, ui::label(11.5f, true, 0.08f), juce::Justification::centred);
}

bool Knob::clicked(const juce::MouseEvent&) { return false; }

void Knob::paint(juce::Graphics& g)
{
    const float w = float(getWidth());
    const float d = diameter;
    const float t = d >= 80.0f ? 8.0f : 6.0f;
    const juce::Point<float> c(w * 0.5f, d * 0.5f);
    const float r = d * 0.5f - t * 0.5f;
    constexpr float start = -juce::MathConstants<float>::pi * 0.75f;
    constexpr float sweep = juce::MathConstants<float>::pi * 1.5f;
    const float frac = maxValue() > 0 ? float(value()) / float(maxValue()) : 0.0f;

    juce::Path trackPath;
    trackPath.addCentredArc(c.x, c.y, r, r, 0.0f, start, start + sweep, true);
    const juce::PathStrokeType stroke(t, juce::PathStrokeType::curved, juce::PathStrokeType::butt);
    g.setColour(ink(theme::current().track));
    g.strokePath(trackPath, stroke);

    const float from = bipolar ? 0.0f : start;
    const float to = start + sweep * frac;
    if (std::abs(to - from) > 0.001f)
    {
        juce::Path valuePath;
        valuePath.addCentredArc(c.x, c.y, r, r, 0.0f, juce::jmin(from, to), juce::jmax(from, to), true);
        g.setColour(ink(theme::current().ink));
        g.strokePath(valuePath, stroke);
    }
    else if (bipolar)
    {
        g.setColour(ink(theme::current().ink));
        g.fillRect(juce::Rectangle<float>(2.0f, t).withCentre({ c.x, c.y - r }));
    }

    const float y = d + float(kLabelGap);
    g.setColour(ink(hover_ ? theme::current().ink : theme::current().secondary));
    drawText(g, currentLabel(), { 0.0f, y, w, labelSize + 3.0f }, ui::label(labelSize), juce::Justification::centred);
    g.setColour(ink(theme::current().ink));
    const auto text = valueText();
    const juce::Rectangle<float> va { 0.0f, y + labelSize + 5.0f, w, valueSize + 4.0f };
    juce::String main = text, unit;
    if (compactUnit)
        if (const int split = text.lastIndexOfChar(' '); split > 0 && text.substring(split + 1).containsOnly("kHzmsdB"))
        {
            main = text.substring(0, split);
            unit = text.substring(split + 1);
        }
    if (unit.isEmpty())
    {
        drawText(g, text, va, ui::label(valueSize), juce::Justification::centred);
        return;
    }
    // number at full size, unit at 75 % on the same baseline; the pair steps down a size, then
    // narrows, when the column is too narrow, so the unit is always there
    float size = valueSize;
    auto width = [&](float s) { return textWidth(ui::label(s), main) + 3.0f + textWidth(ui::label(s * 0.75f), unit); };
    while (size > valueSize - 2.0f && width(size) > w)
        size -= 0.5f;
    const float squeeze = juce::jlimit(0.75f, 1.0f, (w - 2.0f) / width(size));
    const auto mainFont = ui::label(size).withHorizontalScale(squeeze), unitFont = ui::label(size * 0.75f).withHorizontalScale(squeeze);
    const float mainW = width(size) * squeeze - textWidth(unitFont, unit) - 3.0f * squeeze;
    const float total = mainW + 3.0f * squeeze + textWidth(unitFont, unit);
    const float x0 = juce::jmax(0.0f, (w - total) * 0.5f);
    const float baseline = va.getBottom() - 4.0f;
    g.setFont(mainFont);
    g.drawSingleLineText(main, juce::roundToInt(x0), juce::roundToInt(baseline));
    g.setFont(unitFont);
    g.drawSingleLineText(unit, juce::roundToInt(x0 + mainW + 3.0f * squeeze), juce::roundToInt(baseline));
}

//==============================================================================
Segments::Segments(Context& ctx, int ch, int target, std::vector<Seg> segs) : ParamControl(ctx, ch, target), segs_(std::move(segs))
{
    bool g = false;
    if (const auto* def = findDef(target, g))
        label = juce::String(def->label.data(), def->label.size());
    setPadding(18.0f);
}

void Segments::setPadding(float horizontal)
{
    padding_ = horizontal;
    widths_.clear();
    const auto f = ui::label(fontSize, true, 0.045f);
    for (const auto& s : segs_)
    {
        float w = textWidth(f, s.text);
        if (s.first != s.last)
            for (int v = s.first; v <= s.last; ++v)
                w = juce::jmax(w, textWidth(f, uitext::shortValue(target_, v, {})));
        widths_.push_back(std::ceil(w) + padding_);
    }
}

int Segments::preferredWidth() const
{
    float w = 2.0f;
    for (float x : widths_)
        w += x;
    return int(std::ceil(w));
}

juce::Rectangle<float> Segments::segBounds(int i) const
{
    float x = 1.0f;
    for (int k = 0; k < i; ++k)
        x += widths_[size_t(k)];
    return { x, 1.0f, widths_[size_t(i)], float(getHeight()) - 2.0f };
}

void Segments::paint(juce::Graphics& g)
{
    const int v = value();
    const auto f = ui::label(fontSize, true, 0.045f);
    g.setColour(ink(theme::current().secondary));
    g.drawRect(juce::Rectangle<float>(0, 0, float(preferredWidth()), float(getHeight())), 1.0f);
    for (int i = 0; i < int(segs_.size()); ++i)
    {
        const auto& s = segs_[size_t(i)];
        const bool on = v >= s.first && v <= s.last;
        const auto r = segBounds(i);
        if (on)
        {
            g.setColour(ink(theme::current().ink));
            g.fillRect(r);
        }
        const auto text = on && s.first != s.last ? uitext::shortValue(target_, v, {}) : s.text;
        g.setColour(on ? ground() : ink(theme::current().ink));
        drawText(g, text, r, f, juce::Justification::centred);
    }
}

bool Segments::clicked(const juce::MouseEvent& e)
{
    for (int i = 0; i < int(segs_.size()); ++i)
        if (segBounds(i).contains(e.position))
        {
            const auto& s = segs_[size_t(i)];
            if (s.first == s.last)
                change(s.first);
            else
            {
                listSeg_ = i;
                openList();
                listSeg_ = -1;
            }
            return true;
        }
    return true;
}

void Segments::fillList(juce::PopupMenu& m)
{
    if (listSeg_ < 0)
    {
        ParamControl::fillList(m);
        return;
    }
    const auto& s = segs_[size_t(listSeg_)];
    const int cur = value();
    for (int v = s.first; v <= s.last; ++v)
        m.addItem(v + 1, uitext::fullValue(target_, v, param_->getText(param_->convertTo0to1(float(v)), 64)), true, v == cur);
}

//==============================================================================
ToggleBox::ToggleBox(Context& ctx, int ch, int target, juce::String t) : ParamControl(ctx, ch, target), text(std::move(t)) {}

int ToggleBox::preferredWidth() const { return int(std::ceil(textWidth(ui::label(fontSize, true), text))) + 16; }

void ToggleBox::paint(juce::Graphics& g)
{
    const bool on = value() != 0;
    auto r = getLocalBounds().toFloat();
    if (on)
    {
        g.setColour(theme::current().ink);
        g.fillRect(r);
    }
    else
    {
        g.setColour(hover_ ? theme::current().ink : theme::current().secondary);
        g.drawRect(r, 1.0f);
    }
    g.setColour(on ? ground() : theme::current().ink);
    drawText(g, text, r, ui::label(fontSize, true), juce::Justification::centred);
}

bool ToggleBox::clicked(const juce::MouseEvent&)
{
    change(value() != 0 ? 0 : 1);
    return true;
}

//==============================================================================
WaveSelector::WaveSelector(Context& ctx, int ch) : ParamControl(ctx, ch, int(P::ToneWave)) { label = "WAVE"; }

void WaveSelector::paint(juce::Graphics& g)
{
    const int v = value();
    auto r = getLocalBounds().toFloat();
    g.setColour(theme::current().ink);
    g.drawRect(r, 1.0f);
    r = r.reduced(13.0f, 0.0f);
    const auto code = uitext::waveCode(v);
    const auto codeFont = display(22.0f);
    const float cw = juce::jmax(46.0f, textWidth(codeFont, code) + 12.0f);
    g.setColour(theme::current().ink);
    drawText(g, code, r.removeFromLeft(cw).translated(0, 1.0f), codeFont);
    const auto pos = "WAVE " + juce::String(v + 1) + " / " + juce::String(maxValue() + 1);
    g.setColour(hover_ ? theme::current().ink : theme::current().secondary);
    drawText(g, pos, r.removeFromRight(90.0f).translated(0, 2.0f), ui::label(12.0f), juce::Justification::centredRight);
    g.setColour(theme::current().ink);
    drawText(g, uitext::waveName(v), r.translated(0, 1.0f), ui::label(18.0f, true, 0.06f));
}

void WaveSelector::fillList(juce::PopupMenu& m)
{
    const int cur = value();
    juce::String family;
    for (int v = 0; v <= maxValue(); ++v)
    {
        const auto f = uitext::waveFamily(v);
        if (f != family)
        {
            if (v == 9 || v == 22 || v == 35)
                m.addColumnBreak();
            m.addSectionHeader(f);
            family = f;
        }
        m.addItem(v + 1, uitext::waveCode(v) + "   " + uitext::waveName(v), true, v == cur);
    }
}

//==============================================================================
ValueText::ValueText(Context& ctx, int ch, int target, juce::String p) : ParamControl(ctx, ch, target), prefix(std::move(p)) {}

juce::String ValueText::valueText() const { return textFn ? textFn(value()) : ParamControl::valueText(); }

void ValueText::paint(juce::Graphics& g)
{
    const auto f = ui::label(fontSize, semiBold);
    auto r = getLocalBounds().toFloat();
    const auto v = valueText();
    if (prefix.isEmpty())
    {
        g.setColour(ink(theme::current().*(hover_ ? hoverColour : colour)));
        drawText(g, v, r, f, just);
        return;
    }
    const float pw = textWidth(f, prefix + " ");
    const float vw = textWidth(f, v);
    float x = r.getX();
    if (just.testFlags(juce::Justification::right))
        x = r.getRight() - pw - vw;
    else if (just.testFlags(juce::Justification::horizontallyCentred))
        x = r.getCentreX() - (pw + vw) * 0.5f;
    g.setColour(ink(theme::current().*(hover_ ? hoverColour : prefixColour)));
    drawText(g, prefix, { x, r.getY(), pw, r.getHeight() }, f);
    g.setColour(ink(theme::current().*colour));
    drawText(g, v, { x + pw, r.getY(), juce::jmax(vw, r.getRight() - x - pw), r.getHeight() }, f);
}

//==============================================================================
LevelBar::LevelBar(Context& ctx, int ch) : ParamControl(ctx, ch, int(P::Level)) { label = "LEVEL"; }

void LevelBar::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().withSizeKeepingCentre(float(getWidth()), 6.0f);
    g.setColour(theme::current().ink.withAlpha(hover_ ? 0.35f : 0.25f));
    g.fillRect(r);
    g.setColour(theme::current().ink);
    g.fillRect(r.withWidth(r.getWidth() * float(value()) / float(juce::jmax(1, maxValue()))));
}

//==============================================================================
ActionText::ActionText(juce::String t, std::function<void()> fn) : text(std::move(t)), onClick(std::move(fn))
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

int ActionText::preferredWidth() const { return int(std::ceil(textWidth(ui::label(fontSize, semiBold), text.toUpperCase()))) + 2; }

void ActionText::paint(juce::Graphics& g)
{
    const bool enabled = enabledFn ? enabledFn() : true;
    auto c = isMouseOver() && enabled ? theme::current().ink : theme::current().*colour;
    if (!enabled)
        c = c.withMultipliedAlpha(0.45f);
    g.setColour(c);
    drawText(g, text.toUpperCase(), getLocalBounds().toFloat(), ui::label(fontSize, semiBold), just);
}

void ActionText::refresh()
{
    const int enabled = (enabledFn ? enabledFn() : true) ? 1 : 0;
    if (enabled != shownEnabled_)
    {
        shownEnabled_ = enabled;
        repaint();
    }
}

void ActionText::mouseUp(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || !getLocalBounds().contains(e.getPosition()) || e.mouseWasDraggedSinceMouseDown())
        return;
    if ((enabledFn ? enabledFn() : true) && onClick)
        onClick();
}

//==============================================================================
SlideSwitch::SlideSwitch(juce::String t, std::function<bool()> get, std::function<void(bool)> set)
    : text(std::move(t)), get_(std::move(get)), set_(std::move(set))
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void SlideSwitch::paint(juce::Graphics& g)
{
    const bool on = get_ && get_();
    const auto& t = theme::current();
    auto r = getLocalBounds().toFloat();
    // the switch: a pill, filled with the knob at the right when on, outlined with it at the left when off
    auto pill = r.removeFromRight(30.0f).withSizeKeepingCentre(30.0f, 16.0f);
    const float knob = pill.getHeight() - 6.0f;
    if (on)
    {
        g.setColour(t.ink);
        g.fillRoundedRectangle(pill, pill.getHeight() / 2.0f);
        g.setColour(t.ground);
        g.fillEllipse(pill.getRight() - 3.0f - knob, pill.getY() + 3.0f, knob, knob);
    }
    else
    {
        g.setColour(isMouseOver() ? t.ink : t.secondary);
        g.drawRoundedRectangle(pill.reduced(0.5f), (pill.getHeight() - 1.0f) / 2.0f, 1.0f);
        g.fillEllipse(pill.getX() + 3.0f, pill.getY() + 3.0f, knob, knob);
    }
    g.setColour(on || isMouseOver() ? t.ink : t.secondary);
    drawText(g, text, r.withTrimmedRight(8.0f), ui::label(fontSize));
}

void SlideSwitch::mouseUp(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || !getLocalBounds().contains(e.getPosition()) || e.mouseWasDraggedSinceMouseDown())
        return;
    if (get_ && set_)
        set_(!get_());
    refresh();
}

void SlideSwitch::refresh()
{
    const int on = get_ && get_() ? 1 : 0;
    if (on != shown_)
    {
        shown_ = on;
        repaint();
    }
}

//==============================================================================
SetupRow::SetupRow(juce::String l, juce::String tip, std::function<int()> g, std::function<void(int)> s,
                   std::function<juce::String(int)> t, int lo_, int hi_, int def_)
    : label(std::move(l)), tooltip(std::move(tip)), get(std::move(g)), set(std::move(s)), text(std::move(t)), lo(lo_), hi(hi_), def(def_)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

juce::String SetupRow::getTooltip() { return tooltip + ": " + text(get()); }

void SetupRow::refresh()
{
    const int v = get();
    const auto t = text(v);
    if (v != shown_ || t != shownText_)
    {
        shown_ = v;
        shownText_ = t;
        repaint();
    }
}

void SetupRow::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(isMouseOver() ? theme::current().ink : theme::current().secondary);
    drawText(g, label, r, ui::label(14.0f));
    g.setColour(theme::current().ink);
    drawText(g, text(get()), r.withTrimmedLeft(r.getWidth() * 0.45f), ui::label(14.0f), juce::Justification::centredRight);
}

void SetupRow::step(int delta)
{
    const int v = juce::jlimit(lo, hi, get() + delta);
    if (v != get())
        set(v);
    refresh();
}

void SetupRow::mouseDown(const juce::MouseEvent& e)
{
    dragging_ = false;
    dragAnchor_ = get();
    dragStart_ = e.position.y;
    if (e.mods.isPopupMenu())
    {
        juce::Component::SafePointer<SetupRow> safe(this);
        juce::PopupMenu m;
        m.addSectionHeader(tooltip);
        m.addItem("Reset to default (" + text(def) + ")", [safe] { if (safe) { safe->set(safe->def); safe->refresh(); } });
        if (extraMenu)
            extraMenu(m);
        showPopup(m, this);
    }
    else if (e.mods.isCommandDown())
    {
        set(def);
        refresh();
    }
}

void SetupRow::mouseDrag(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isCommandDown())
        return;
    const float d = dragStart_ - e.position.y;
    if (!dragging_ && std::abs(d) < 3.0f)
        return;
    dragging_ = true;
    const int v = juce::jlimit(lo, hi, dragAnchor_ + juce::roundToInt(d / (e.mods.isShiftDown() ? 20.0f : 10.0f)));
    if (v != get())
        set(v);
    refresh();
}

void SetupRow::mouseUp(const juce::MouseEvent& e)
{
    if (dragging_ || e.mods.isPopupMenu() || e.mods.isCommandDown() || e.getNumberOfClicks() > 1)
        return;
    juce::Component::SafePointer<SetupRow> safe(this);
    juce::Timer::callAfterDelay(juce::MouseEvent::getDoubleClickTimeout() + 20, [safe, n = ++clickToken_]
    {
        if (safe == nullptr || safe->clickToken_ != n)
            return;
        juce::PopupMenu m;
        const int cur = safe->get();
        const int count = safe->hi - safe->lo + 1;
        if (count > 24)
        {
            for (int start = safe->lo; start <= safe->hi; start += 12)
            {
                juce::PopupMenu sub;
                for (int v = start; v <= juce::jmin(safe->hi, start + 11); ++v)
                    sub.addItem(v - safe->lo + 1, safe->text(v), true, v == cur);
                m.addSubMenu(safe->text(start) + " to " + safe->text(juce::jmin(safe->hi, start + 11)), sub, true, nullptr,
                             cur >= start && cur <= start + 11);
            }
        }
        else
            for (int v = safe->lo; v <= safe->hi; ++v)
                m.addItem(v - safe->lo + 1, safe->text(v), true, v == cur);
        if (safe->extraMenu)
        {
            m.addSeparator();
            safe->extraMenu(m);
        }
        showPopup(m, safe.getComponent(), [safe](int r)
        {
            if (safe != nullptr && r > 0)
            {
                safe->set(safe->lo + r - 1);
                safe->refresh();
            }
        });
    });
}

void SetupRow::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    ++clickToken_;
    set(def);
    refresh();
}

void SetupRow::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const float dy = w.isReversed ? -w.deltaY : w.deltaY;
    if (dy > 0.0f || dy < 0.0f)
        step(dy > 0 ? 1 : -1);
}
} // namespace ui
