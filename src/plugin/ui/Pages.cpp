#include "Pages.h"

#include "ParamSpec.h"
#include "UiText.h"

#include <cmath>

namespace ui
{
namespace
{
using P = syd::Param;
using PP = PluginProcessor;

juce::String waveNameOf(Context& ctx, int ch) { return uitext::waveName(ctx.value(ch, int(P::ToneWave))); }

float levelGain(Context& ctx, int ch)
{
    const float l = float(ctx.value(ch, int(P::Level))) / 50.0f;
    return l * l; // 40 log10(L / 50) dB (D11)
}

float meterFraction(float peak)
{
    if (peak <= 0.0f)
        return 0.0f;
    const float db = 20.0f * std::log10(peak);
    return juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 48.0f);
}

juce::String dbText(int v, int top)
{
    if (v <= 0)
        return "OFF";
    return juce::String(40.0 * std::log10(double(v) / top), 1) + " dB";
}

void drawNumeral(juce::Graphics& g, const juce::String& text, float x, float baseline, float px, juce::Colour c)
{
    g.setColour(c);
    g.setFont(display(px, -0.02f));
    g.drawSingleLineText(text, juce::roundToInt(x), juce::roundToInt(baseline));
}


const char* const kVelocityCurves[] = { "LIN", "LOG 1", "LOG 2", "LOG 3", "OFFSET 1", "OFFSET 2" };
} // namespace

//==============================================================================
MasterPanel::MasterPanel(Context& ctx)
    : ctx_(ctx),
      keep_(PP::kSingle ? "KEEP FX WHEN LOADING SOUNDS" : "KEEP FX WHEN LOADING KITS", [&p = ctx.proc] { return p.keepMasterFx(); },
            [&p = ctx.proc](bool on) { p.setKeepMasterFx(on); })
{
    keep_.setTooltip(PP::kSingle
                         ? "On: loading a sound leaves the master effects as they are. Off: each sound brings the master effects "
                           "saved with it, and sounds saved without them turn the effects off"
                         : "On: loading a kit leaves the master effects as they are. Off: each kit brings the master effects saved "
                           "with it, and kits saved without them (the built-in kits) turn the effects off");
    addAndMakeVisible(keep_);
    using namespace syd::host;
    for (const int target : { kMasterCompressor, kMasterDrive, kMasterCrunch, kMasterTransients })
    {
        auto k = std::make_unique<Knob>(ctx, -1, target, 42.0f);
        k->bipolar = target == kMasterTransients;
        addAndMakeVisible(*k);
        knobs_.push_back(std::move(k));
    }
    shownOn_ = anyOn();
}

void MasterPanel::resized()
{
    const int h = knobs_.front()->preferredHeight();
    for (size_t i = 0; i < knobs_.size(); ++i)
        knobs_[i]->setBounds(int(i % 2) * kWidth / 2, 36 + int(i / 2) * (h + 10), kWidth / 2, h);
    keep_.setBounds(0, kHeight - 20, kWidth, 18);
}

bool MasterPanel::anyOn() const
{
    for (const auto& k : knobs_)
        if (k->value() != k->defaultValue())
            return true;
    return false;
}

void MasterPanel::refresh()
{
    keep_.refresh();
    if (anyOn() != shownOn_)
    {
        shownOn_ = !shownOn_;
        repaint(0, 0, getWidth(), 30);
    }
}

void MasterPanel::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(theme::current().secondary);
    g.fillRect(r.removeFromTop(1.0f));
    r.removeFromTop(12.0f);
    const auto caption = r.removeFromTop(15.0f);
    g.setColour(shownOn_ ? theme::current().ink : theme::current().secondary);
    drawText(g, "MASTER FX", caption, label(12.0f));
    // Syd Drums: channels sent to OUT 1..6 skip them
    if (!PP::kSingle)
    {
        g.setColour(theme::current().secondary.withAlpha(0.6f));
        drawText(g, "MAIN OUT", caption, label(12.0f), juce::Justification::centredRight);
    }
}

//==============================================================================
void Readout::refresh()
{
    juce::String now;
    if (auto* p = ctx_.lastTouched)
        now = p->getName(128) + "|" + p->getCurrentValueAsText();
    if (now != shown_)
    {
        shown_ = now;
        repaint();
    }
}

void Readout::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(theme::current().secondary);
    g.fillRect(r.removeFromTop(1.0f));
    auto* p = ctx_.lastTouched;
    r.removeFromTop(12.0f);
    juce::String name = "LAST TOUCHED";
    juce::String value;
    if (p != nullptr)
    {
        name << " " << kDot << " " << p->getName(128).toUpperCase();
        const int v = Context::value(p);
        value = uitext::fullValue(ctx_.lastTarget, v, p->getText(p->convertTo0to1(float(v)), 64));
    }
    g.setColour(theme::current().secondary);
    drawText(g, name, r.removeFromTop(15.0f), label(12.0f));
    r.removeFromTop(8.0f);

    // Michroma at 34 px as in the sketch, on one line: a unit at the end ("Hz", "ms", "dB)") is set
    // smaller on the same baseline, and the whole shrinks when it is still too wide
    g.setColour(theme::current().ink);
    const float w = r.getWidth();
    juce::String main = value, unit;
    if (const int split = value.lastIndexOfChar(' '); split > 0)
    {
        const auto last = value.substring(split + 1);
        if (last.length() <= 4 && last.containsAnyOf("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"))
        {
            main = value.substring(0, split);
            unit = last;
        }
    }
    float px = 34.0f;
    auto width = [&](float size)
    {
        return textWidth(display(size), main) + (unit.isEmpty() ? 0.0f : 6.0f + textWidth(display(size * 0.5f), unit));
    };
    while (px > 12.0f && width(px) > w)
        px -= 1.0f;
    const float baseline = r.getY() + px * 0.95f;
    g.setFont(display(px));
    g.drawSingleLineText(main, juce::roundToInt(r.getX()), juce::roundToInt(baseline));
    if (unit.isNotEmpty())
    {
        g.setFont(display(px * 0.5f));
        g.drawSingleLineText(unit, juce::roundToInt(r.getX() + textWidth(display(px), main) + 6.0f), juce::roundToInt(baseline));
    }
}

//==============================================================================
StatusStrip::StatusStrip(Context& ctx, Actions& actions) : ctx_(ctx), actions_(actions), master_(ctx, -1, syd::host::kMasterLevel, "MASTER")
{
    master_.colour = &Palette::stripInk;
    master_.prefixColour = &Palette::stripInk;
    master_.hoverColour = &Palette::stripInk;
    master_.textFn = [](int v) { return dbText(v, 127); };
    addAndMakeVisible(master_);
}

juce::Rectangle<float> StatusStrip::cell(int i) const
{
    return { 260.0f + 160.0f * float(i), 0.0f, 160.0f, 44.0f }; // Single: one cell of the same width
}

juce::Rectangle<float> StatusStrip::light(int i) const { return { cell(i).getX() + 14.0f, 17.0f, 10.0f, 10.0f }; }
juce::Rectangle<float> StatusStrip::menuArea() const { return { 20.0f, 8.0f, 70.0f, 28.0f }; }
juce::Rectangle<float> StatusStrip::updateArea() const { return { 104.0f, 12.0f, 130.0f, 20.0f }; }
juce::Rectangle<float> StatusStrip::clipArea() const { return { 1328.0f, 12.0f, 40.0f, 20.0f }; }

void StatusStrip::resized() { master_.setBounds(1240, 10, 86, 24); }

void StatusStrip::paint(juce::Graphics& g)
{
    const auto& pal = theme::current();
    g.fillAll(pal.strip);
    const double now = juce::Time::getMillisecondCounterHiRes();

    // menu, and the update notice when there is a newer version
    const bool overMenu = menuArea().contains(mouse_) && isMouseOver();
    g.setColour(overMenu ? pal.stripInk : pal.stripSecondary);
    drawText(g, "MENU", menuArea().withTrimmedLeft(8.0f), label(14.0f, true, 0.08f));
    {
        const float x = menuArea().getX() + 8.0f + textWidth(label(14.0f, true, 0.08f), "MENU") + 8.0f;
        juce::Path p;
        p.startNewSubPath(x, 19.5f);
        p.lineTo(x + 4.0f, 23.5f);
        p.lineTo(x + 8.0f, 19.5f);
        g.strokePath(p, juce::PathStrokeType(1.6f));
    }
    if (const auto v = actions_.updateVersion ? actions_.updateVersion() : juce::String(); v.isNotEmpty())
    {
        const auto f = label(12.0f, true, 0.08f);
        const auto text = "UPDATE " + v;
        auto r = updateArea().withWidth(textWidth(f, text) + 14.0f);
        g.setColour(pal.stripInk);
        g.fillRect(r);
        g.setColour(pal.strip);
        drawText(g, text, r, f, juce::Justification::centred);
    }

    const int page = actions_.page ? actions_.page() : 0;
    for (int i = 0; i < PP::kChannels; ++i)
    {
        const auto c = cell(i);
        if (!PP::kSingle && page == i + 1)
        {
            g.setColour(pal.stripSelected);
            g.fillRect(c);
        }
        g.setColour(pal.stripLine);
        g.fillRect(c.withWidth(1.0f));
        const bool lit = now < ctx_.hitFlashUntil[size_t(i)];
        const auto l = light(i);
        if (lit)
        {
            g.setColour(pal.stripInk);
            g.fillEllipse(l);
        }
        else
        {
            g.setColour(l.expanded(6.0f).contains(mouse_) && isMouseOver() ? pal.stripSecondary : pal.stripRing);
            g.drawEllipse(l.reduced(1.0f), 2.0f);
        }
        const bool muted = ctx_.muted(i);
        float x = l.getRight() + 8.0f;
        if (!PP::kSingle)
        {
            const auto f = label(14.0f);
            const auto tag = ctx_.tag(i);
            const juce::String t = juce::String(i + 1);
            g.setColour(muted ? pal.stripMuted : pal.stripInk);
            drawText(g, t, { x, 0.0f, 20.0f, 44.0f }, f);
            x += textWidth(f, t) + 8.0f;
            if (tag == "SOLO")
            {
                const float tw = tagWidth(tag);
                drawTag(g, { x, 14.0f, tw, 16.0f }, tag, pal.strip, true, &Palette::stripInk);
                x += tw + 8.0f;
            }
            else if (tag.isNotEmpty())
            {
                g.setColour(pal.stripMuted);
                drawText(g, tag, { x, 0.0f, 60.0f, 44.0f }, f);
                x += textWidth(f, tag) + 8.0f;
            }
        }
        const auto bar = juce::Rectangle<float>(x, 19.0f, c.getRight() - 14.0f - x, 6.0f);
        g.setColour(pal.stripLine);
        g.fillRect(bar);
        g.setColour(pal.stripInk);
        g.fillRect(bar.withWidth(bar.getWidth() * meter_[size_t(i)]));
    }

    // master cell: level, clip, main meter
    g.setColour(pal.stripLine);
    g.fillRect(1220.0f, 0.0f, 1.0f, 44.0f);
    const bool clip = now < clipUntil_;
    const auto cr = clipArea();
    if (clip)
    {
        g.setColour(pal.clip);
        g.fillRect(cr);
        g.setColour(pal.clipInk);
    }
    else
    {
        g.setColour(pal.stripRing);
        g.drawRect(cr, 1.0f);
        g.setColour(pal.stripMuted);
    }
    drawText(g, "CLIP", cr, label(14.0f, true), juce::Justification::centred);
    const auto mbar = juce::Rectangle<float>(1376.0f, 19.0f, 44.0f, 6.0f);
    g.setColour(pal.stripLine);
    g.fillRect(mbar);
    g.setColour(pal.stripInk);
    g.fillRect(mbar.withWidth(mbar.getWidth() * mainMeter_));
}

void StatusStrip::mouseMove(const juce::MouseEvent& e)
{
    mouse_ = e.position;
    repaint();
}

void StatusStrip::mouseUp(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown())
        return;
    const auto p = e.position;
    if (menuArea().contains(p))
    {
        if (actions_.mainMenu)
            actions_.mainMenu(this);
        return;
    }
    if (updateArea().contains(p) && actions_.updateVersion && actions_.updateVersion().isNotEmpty())
    {
        if (actions_.openUpdate)
            actions_.openUpdate();
        return;
    }
    if (clipArea().contains(p))
    {
        clipUntil_ = 0;
        repaint();
        return;
    }
    for (int i = 0; i < PP::kChannels; ++i)
    {
        if (light(i).expanded(8.0f, 12.0f).contains(p))
        {
            ctx_.proc.audition(i);
            return;
        }
        if (!PP::kSingle && cell(i).contains(p))
        {
            actions_.selectPage(i + 1);
            return;
        }
    }
}

juce::String StatusStrip::getTooltip()
{
    const auto p = mouse_;
    if (menuArea().contains(p))
        return "Presets, import, check for updates";
    if (updateArea().contains(p) && actions_.updateVersion && actions_.updateVersion().isNotEmpty())
        return "A newer version is out: click to open the download page";
    if (clipArea().contains(p))
        return "Lights when an output reaches full scale. Click to clear";
    for (int i = 0; i < PP::kChannels; ++i)
    {
        if (light(i).expanded(8.0f, 12.0f).contains(p))
            return PP::kSingle ? juce::String("Play the sound") : "Play channel " + juce::String(i + 1);
        if (!PP::kSingle && cell(i).contains(p))
            return "Show channel " + juce::String(i + 1);
    }
    return {};
}

void StatusStrip::tick()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < PP::kChannels; ++i)
    {
        const auto h = ctx_.proc.hitCount(i);
        if (h != hits_[size_t(i)])
        {
            hits_[size_t(i)] = h;
            ctx_.hitFlashUntil[size_t(i)] = now + 110.0;
        }
        float peak = ctx_.proc.takeChannelPeak(i) * levelGain(ctx_, i);
        if (ctx_.muted(i))
            peak = 0.0f;
        meter_[size_t(i)] = juce::jmax(meterFraction(peak), meter_[size_t(i)] - 0.03f);
    }
    mainMeter_ = juce::jmax(meterFraction(ctx_.proc.takeMainPeak()), mainMeter_ - 0.03f);
    if (ctx_.proc.takeClip())
        clipUntil_ = now + 1500.0;

    // Repaint only when the lights, meters, clip, mute and solo marks or the page changed: an
    // idle editor then draws nothing.
    Shown s;
    for (int i = 0; i < PP::kChannels; ++i)
    {
        s.lit[size_t(i)] = now < ctx_.hitFlashUntil[size_t(i)];
        s.muted[size_t(i)] = ctx_.muted(i);
        if (!PP::kSingle)
            s.tag[size_t(i)] = ctx_.tag(i);
        s.meter[size_t(i)] = meter_[size_t(i)];
    }
    s.mainMeter = mainMeter_;
    s.clip = now < clipUntil_;
    s.page = actions_.page ? actions_.page() : 0;
    if (s == shown_)
        return;
    shown_ = s;
    repaint();
}

void StatusStrip::setDemo(int ch, bool lit, float meter)
{
    if (ch < 0)
    {
        mainMeter_ = meter;
        if (lit)
            clipUntil_ = juce::Time::getMillisecondCounterHiRes() + 1.0e9;
        return;
    }
    ctx_.hitFlashUntil[size_t(ch)] = lit ? juce::Time::getMillisecondCounterHiRes() + 1.0e9 : 0.0;
    meter_[size_t(ch)] = meter;
}

//==============================================================================
Header::Header(Context& ctx, Actions& actions) : ctx_(ctx), actions_(actions) {}

juce::Rectangle<float> Header::prevArea() const
{
    const auto f = label(14.0f);
    const float x = 288.0f + textWidth(f, actions_.presetPosition().toUpperCase()) + 16.0f;
    return { x - 6.0f, float(getHeight()) - 34.0f, 26.0f, 32.0f };
}

juce::Rectangle<float> Header::nameArea() const
{
    const auto p = prevArea();
    const float w = textWidth(display(nameSize(), 0.01f), actions_.presetName().toUpperCase());
    return { p.getRight() + 8.0f, p.getY(), w + 30.0f, p.getHeight() };
}

juce::Rectangle<float> Header::nextArea() const
{
    const auto n = nameArea();
    return { n.getRight(), n.getY(), 26.0f, n.getHeight() };
}

juce::Rectangle<float> Header::navTab(int i) const
{
    const auto f = label(14.0f, true);
    float x = 1412.0f;
    float widths[7];
    for (int k = 0; k < 7; ++k)
    {
        widths[k] = std::round(textWidth(f, k == 0 ? "KIT" : juce::String(k)) + 32.0f);
        widths[k] = juce::jmax(widths[k], 39.0f);
    }
    for (int k = 6; k >= i; --k)
        x -= widths[k];
    return { x, float(getHeight()) - 35.0f, widths[i], 34.0f };
}

juce::Rectangle<float> Header::themeSquare(int i) const
{
    // 14 px squares, 8 px apart, right-aligned with the page switch, 12 px above it
    const float top = float(getHeight()) - 35.0f - 12.0f - 14.0f;
    return { 1412.0f - 14.0f - float(1 - i) * 22.0f, top, 14.0f, 14.0f };
}

theme::Id Header::themeOf(int i) const
{
    // the two themes not in use, in the order red, black, white
    int k = 0;
    for (int id = 0; id < theme::kCount; ++id)
        if (theme::Id(id) != theme::currentId() && k++ == i)
            return theme::Id(id);
    return theme::Id::red;
}

juce::Rectangle<float> Header::navArea() const
{
    if (PP::kSingle)
        return {};
    return navTab(0).getUnion(navTab(6));
}

void Header::paint(juce::Graphics& g)
{
    const float h = float(getHeight());
    drawLogo(g, { 28.0f, h - 53.0f, 220.0f, 47.2f });

    const auto pos = actions_.presetPosition().toUpperCase();
    const auto name = actions_.presetName().toUpperCase();
    const auto mouse = getMouseXYRelative().toFloat();
    const bool over = isMouseOver();
    const float cy = h - 18.0f;
    g.setColour(theme::current().secondary);
    drawText(g, pos, { 288.0f, cy - 10.0f, 400.0f, 20.0f }, label(14.0f));
    const auto pa = prevArea(), na = nameArea(), xa = nextArea();
    drawChevron(g, pa.withSizeKeepingCentre(14.0f, 14.0f).withY(cy - 7.0f), false,
                over && pa.contains(mouse) ? theme::current().ink : theme::current().ink.withAlpha(0.85f));
    g.setColour(theme::current().ink);
    g.setFont(display(nameSize(), 0.01f));
    const float nw = textWidth(display(nameSize(), 0.01f), name);
    g.drawText(name, juce::Rectangle<float>(na.getX(), cy - nameSize() * 0.75f, nw + 4.0f, nameSize() * 1.5f),
               juce::Justification::centredLeft, false);
    if (actions_.presetChanged && actions_.presetChanged())
        g.fillEllipse(juce::Rectangle<float>(9.0f, 9.0f).withCentre({ na.getX() + nw + 18.0f, cy }));
    drawChevron(g, xa.withSizeKeepingCentre(14.0f, 14.0f).withY(cy - 7.0f), true,
                over && xa.contains(mouse) ? theme::current().ink : theme::current().ink.withAlpha(0.85f));
    if (over && na.contains(mouse))
    {
        g.setColour(theme::current().ink.withAlpha(0.5f));
        g.fillRect(na.getX(), cy + nameSize() * 0.62f, nw, 1.0f);
    }

    for (int i = 0; i < 2; ++i)
    {
        const auto r = themeSquare(i);
        g.setColour(theme::palette(themeOf(i)).ground);
        g.fillRect(r);
        g.setColour(theme::current().ink);
        g.drawRect(r, 1.0f);
        if (over && r.expanded(4.0f).contains(mouse))
            g.drawRect(r.expanded(3.0f), 1.0f);
    }

    if (!PP::kSingle)
    {
        const int page = actions_.page();
        g.setColour(theme::current().ink);
        g.drawRect(navArea(), 1.0f);
        for (int i = 0; i < 7; ++i)
        {
            const auto r = navTab(i);
            const bool on = page == i;
            if (on)
            {
                g.setColour(theme::current().ink);
                g.fillRect(r);
            }
            g.setColour(on ? theme::current().ground : (over && r.contains(mouse) ? theme::current().ink : theme::current().ink.withAlpha(0.92f)));
            drawText(g, i == 0 ? juce::String("KIT") : juce::String(i), r, label(14.0f, true), juce::Justification::centred);
        }
    }
}

void Header::refresh()
{
    const auto n = actions_.presetName(), p = actions_.presetPosition();
    const bool c = actions_.presetChanged();
    const int page = actions_.page();
    if (n != shownName_ || p != shownPos_ || c != shownChanged_ || page != shownPage_)
    {
        shownName_ = n;
        shownPos_ = p;
        shownChanged_ = c;
        shownPage_ = page;
        repaint();
    }
}

void Header::mouseDown(const juce::MouseEvent& e)
{
    pressOnName_ = false;
    dragging_ = false;
    if (e.mods.isPopupMenu())
        return;
    const auto p = e.position;
    for (int i = 0; i < 2; ++i)
        if (themeSquare(i).expanded(4.0f).contains(p))
        {
            if (actions_.selectTheme)
                actions_.selectTheme(themeOf(i));
            return;
        }
    if (prevArea().contains(p))
        actions_.stepPreset(-1);
    else if (nextArea().contains(p))
        actions_.stepPreset(1);
    else if (nameArea().contains(p))
    {
        pressOnName_ = true;
        dragStart_ = p.y;
    }
    else if (!PP::kSingle)
        for (int i = 0; i < 7; ++i)
            if (navTab(i).contains(p))
                actions_.selectPage(i);
    repaint();
}

void Header::mouseDrag(const juce::MouseEvent& e)
{
    if (!pressOnName_)
        return;
    const float d = dragStart_ - e.position.y;
    const int steps = int(d / 18.0f);
    if (steps == 0)
        return;
    if (!dragging_)
    {
        dragging_ = true;
        actions_.beginPresetDrag();
    }
    actions_.stepPreset(steps);
    dragStart_ -= float(steps) * 18.0f;
}

void Header::mouseUp(const juce::MouseEvent& e)
{
    if (dragging_)
    {
        dragging_ = false;
        actions_.endPresetDrag();
    }
    else if (pressOnName_ && nameArea().contains(e.position))
        actions_.presetMenu(this);
    pressOnName_ = false;
}

void Header::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (!nameArea().getUnion(prevArea()).getUnion(nextArea()).contains(e.position))
        return;
    const float dy = w.isReversed ? -w.deltaY : w.deltaY;
    wheelAccum_ += w.isSmooth ? dy * 12.0f : (dy > 0 ? 1.0f : dy < 0 ? -1.0f : 0.0f);
    const int steps = int(wheelAccum_);
    if (steps == 0)
        return;
    wheelAccum_ -= float(steps);
    actions_.stepPreset(steps);
}

juce::String Header::getTooltip()
{
    const auto p = getMouseXYRelative().toFloat();
    for (int i = 0; i < 2; ++i)
        if (themeSquare(i).expanded(4.0f).contains(p))
            return theme::name(themeOf(i));
    if (prevArea().contains(p))
        return "Previous preset";
    if (nextArea().contains(p))
        return "Next preset";
    if (nameArea().contains(p))
        return (PP::kSingle ? juce::String("Click to browse and hear the sounds") : juce::String("Click to browse and hear the kits and sounds")) + ". Drag up or down, or scroll, to step through them"
               + juce::String(actions_.presetChanged() ? ". The dot: changed since it was loaded" : "");
    if (!PP::kSingle)
        for (int i = 0; i < 7; ++i)
            if (navTab(i).contains(p))
                return i == 0 ? juce::String("The whole kit") : "Channel " + juce::String(i);
    return {};
}

//==============================================================================
void NameEntry::open(juce::Component& parent, juce::Rectangle<int> area, float fontPx, Context& ctx, int ch)
{
    editor_ = std::make_unique<juce::TextEditor>();
    editor_->setBounds(area.withHeight(juce::jmax(area.getHeight(), 22)));
    editor_->setFont(label(fontPx, true, 0.08f));
    editor_->setJustification(juce::Justification::centredLeft);
    editor_->setIndents(4, 0);
    editor_->setBorder({ 1, 1, 1, 1 });
    editor_->setInputRestrictions(Kit::kMaxChannelName);
    editor_->setText(ctx.proc.channelName(ch), false);
    editor_->selectAll();
    editor_->setTooltip("Up to 16 characters. Enter keeps it, Escape cancels, empty shows the wave");
    auto* editor = editor_.get();
    auto close = [this, editor, &ctx, ch, safe = juce::Component::SafePointer<juce::Component>(&parent)](bool commit)
    {
        if (safe == nullptr || editor_.get() != editor || !editor->isVisible())
            return;
        editor->setVisible(false);
        if (commit)
        {
            const auto text = editor->getText();
            ctx.proc.undoable([&] { ctx.proc.setChannelName(ch, text); });
        }
        juce::MessageManager::callAsync([this, editor, safe]
        {
            if (safe != nullptr && editor_.get() == editor)
                editor_.reset();
        });
        safe->repaint();
    };
    editor_->onReturnKey = [close] { close(true); };
    editor_->onEscapeKey = [close] { close(false); };
    editor_->onFocusLost = [close] { close(true); };
    parent.addAndMakeVisible(*editor_);
    editor_->grabKeyboardFocus();
}

//==============================================================================
KitColumn::KitColumn(Context& ctx, Actions& actions, int ch)
    : ctx_(ctx), actions_(actions), ch_(ch), mute_(ctx, ch, syd::host::kMute, "M"), solo_(ctx, ch, syd::host::kSolo, "S"),
      group_(ctx, ch, int(P::MuteGroup), "GROUP"), level_(ctx, ch, int(P::Level)), pan_(ctx, ch, int(P::Pan)), bar_(ctx, ch)
{
    struct Q
    {
        P p;
        const char* label;
        bool bipolar;
    };
    const Q quick[] = { { P::TonePitch, "PITCH", false },      { P::ToneBend, "BEND", true },
                        { P::ToneDecay, "DECAY", false },      { P::Mix, "MIX", false },
                        { P::NoiseFilterFreq, "NOISE FREQ", false }, { P::NoiseDecay, "NOISE DECAY", false },
                        { P::ClickLevel, "CLICK", false },     { P::DistAmount, "DRIVE", false } };
    for (const auto& q : quick)
    {
        auto k = std::make_unique<Knob>(ctx, ch, int(q.p), 60.0f);
        k->setLarge();
        k->compactUnit = q.p == P::TonePitch;
        k->label = q.label;
        k->bipolar = q.bipolar;
        addAndMakeVisible(*k);
        knobs_.push_back(std::move(k));
    }
    group_.fontSize = 12.0f;
    level_.textFn = [](int v) { return juce::String(v); };
    pan_.just = juce::Justification::centredRight;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &mute_, &solo_, &group_, &level_, &pan_, &bar_ })
        addAndMakeVisible(c);
}

void KitColumn::resized()
{
    mute_.setBounds(14, 140, mute_.preferredWidth(), 20);
    solo_.setBounds(mute_.getRight() + 6, 140, solo_.preferredWidth(), 20);
    group_.setBounds(getWidth() - 14 - group_.preferredWidth(), 140, group_.preferredWidth(), 20);
    // four rows of knobs down to the level row near the bottom of the window
    const int kw = (getWidth() - 28 - 8) / 2;
    for (size_t i = 0; i < knobs_.size(); ++i)
        knobs_[i]->setBounds(14 + int(i % 2) * (kw + 8), 178 + int(i / 2) * 128, kw, knobs_[i]->preferredHeight());
    const int ly = getHeight() - 26;
    level_.setBounds(14, ly, 28, 20);
    level_.fontSize = 16.0f;
    pan_.fontSize = 16.0f;
    pan_.setBounds(getWidth() - 14 - 38, ly, 38, 20);
    bar_.setBounds(48, ly, getWidth() - 14 - 38 - 8 - 48, 20);
}

void KitColumn::paint(juce::Graphics& g)
{
    const bool muted = ctx_.muted(ch_);
    g.fillAll(muted ? theme::current().mutedGround : theme::current().ground);
    g.setColour(theme::current().hairline);
    g.fillRect(0, 0, 1, getHeight());
    // a hit lights the top edge of the column, as long as the dot in the strip
    if (ctx_.hitLit(ch_))
    {
        g.setColour(theme::current().ink);
        g.fillRect(0, 0, getWidth(), 6);
    }
    const auto numeral = juce::String(ch_ + 1);
    drawNumeral(g, numeral, 12.0f, 98.0f, 92.0f, muted ? theme::current().mutedNumeral : theme::current().ink);
    const int wave = ctx_.value(ch_, int(P::ToneWave));
    const auto code = uitext::waveCode(wave), name = uitext::waveName(wave);
    const auto note = uitext::noteName(ctx_.proc.setup(PP::kMidiNote, ch_));
    const auto noteFont = label(20.0f, false, 0.08f);
    const float noteW = textWidth(noteFont, note) + 2.0f;
    const auto channelName = ctx_.proc.channelName(ch_).toUpperCase();
    if (channelName.isNotEmpty())
    {
        // the head row of the sketch: the channel name, the note at the right; the wave moves
        // to two small pale lines beside the numeral, level with its top
        g.setColour(theme::current().ink);
        drawText(g, channelName, nameArea(), label(20.0f, true, 0.08f));
        const float x0 = 12.0f + textWidth(display(92.0f, -0.02f), numeral) + 10.0f, x1 = float(getWidth()) - 14.0f;
        g.setColour(theme::current().secondary);
        drawText(g, code, { x0, 26.0f, x1 - x0, 16.0f }, display(12.0f), juce::Justification::centredRight);
        drawText(g, name, { x0, 43.0f, x1 - x0, 16.0f }, label(13.0f, false, 0.05f), juce::Justification::centredRight);
    }
    else
    {
        // no name: the head row reads as a value, wave code in Michroma and full name one step
        // smaller in pale red
        const auto codeFont = display(14.0f);
        const float codeW = textWidth(codeFont, code) + 6.0f;
        g.setColour(theme::current().secondary);
        drawText(g, code, { 14.0f, 112.0f, codeW, 22.0f }, codeFont);
        drawText(g, name, { 14.0f + codeW, 111.0f, float(getWidth()) - 28.0f - noteW - 14.0f - codeW, 22.0f }, label(16.0f, true, 0.05f));
    }
    // the note in white with a clear gap before it
    g.setColour(theme::current().ink);
    drawText(g, note, { float(getWidth()) - 14.0f - noteW, 110.0f, noteW, 22.0f }, noteFont, juce::Justification::centredRight);
    if (const auto tag = ctx_.tag(ch_); tag.isNotEmpty())
        drawTag(g, { float(solo_.getRight() + 6), 141.0f, juce::jmin(tagWidth(tag), float(group_.getX() - solo_.getRight() - 14)), 18.0f }, tag,
                muted ? theme::current().mutedGround : theme::current().ground, tag != "SILENT");
}

juce::Rectangle<float> KitColumn::nameArea() const
{
    const auto note = uitext::noteName(ctx_.proc.setup(PP::kMidiNote, ch_));
    const float noteW = textWidth(label(20.0f, false, 0.08f), note) + 2.0f;
    return { 14.0f, 110.0f, float(getWidth()) - 28.0f - noteW - 10.0f, 24.0f };
}

void KitColumn::mouseUp(const juce::MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown() || e.position.y > 134.0f || entry_.isOpen())
        return;
    if (e.mods.isPopupMenu())
    {
        actions_.channelMenu(ch_, this);
        return;
    }
    if (e.getNumberOfClicks() > 1)
        return;
    if (!nameArea().contains(e.position))
    {
        actions_.selectPage(ch_ + 1);
        return;
    }
    // on the name a double-click renames, so the click opens the channel only after the
    // double-click time has passed without a second click
    const int token = ++clickToken_;
    juce::Timer::callAfterDelay(juce::MouseEvent::getDoubleClickTimeout(), [safe = SafePointer<KitColumn>(this), token]
    {
        if (safe != nullptr && safe->clickToken_ == token && !safe->entry_.isOpen())
            safe->actions_.selectPage(safe->ch_ + 1);
    });
}

void KitColumn::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (!e.mods.isPopupMenu() && nameArea().contains(e.position))
        startRename();
}

void KitColumn::startRename()
{
    ++clickToken_; // a pending click no longer opens the channel
    entry_.open(*this, nameArea().toNearestInt().expanded(4, 1), 20.0f, ctx_, ch_);
}

juce::String KitColumn::getTooltip()
{
    if (nameArea().contains(getMouseXYRelative().toFloat()))
        return "Click: show channel " + juce::String(ch_ + 1) + ". Double-click: rename it";
    return {};
}

void KitColumn::refresh()
{
    const bool m = ctx_.muted(ch_);
    const auto n = ctx_.proc.channelName(ch_) + "|" + waveNameOf(ctx_, ch_);
    const auto note = uitext::noteName(ctx_.proc.setup(PP::kMidiNote, ch_)) + ctx_.tag(ch_);
    const bool lit = ctx_.hitLit(ch_);
    if (m != shownMuted_ || n != shownName_ || note != shownNote_)
    {
        shownMuted_ = m;
        shownName_ = n;
        shownNote_ = note;
        shownLit_ = lit;
        repaint();
    }
    else if (lit != shownLit_)
    {
        shownLit_ = lit;
        repaint(0, 0, getWidth(), 6); // only the hit light along the top edge
    }
}

//==============================================================================
KitPage::KitPage(Context& ctx, Actions& actions)
    : ctx_(ctx), actions_(actions), save_("Save", [&a = actions] { a.saveKit(); }),
      random_("Random kit", [&a = actions] { a.randomKit(); }),
      undo_("Undo", [&c = ctx] { c.proc.undo(); }), redo_("Redo", [&c = ctx] { c.proc.redo(); }),
      sync_(ctx, -1, syd::host::kEchoSync, "SYNC"), division_(ctx, -1, syd::host::kEchoDivision),
      tempo_(ctx, -1, syd::host::kEchoTempo),
      midiIn_("MIDI IN", "MIDI channel of the note map (all channels: OMNI)", [&c = ctx] { return c.proc.midiChannel(); },
              [&c = ctx](int v) { c.proc.setMidiChannel(v); },
              [](int v) { return v == 0 ? juce::String("OMNI") : juce::String(v); }, 0, 16, 0),
      master_(ctx), readout_(ctx)
{
    save_.setTooltip("Store the kit in the USER bank");
    random_.setTooltip("A new sound on every channel, drawn from the factory sounds. Undo goes back");
    undo_.enabledFn = [&c = ctx] { return c.proc.canUndo(); };
    redo_.enabledFn = [&c = ctx] { return c.proc.canRedo(); };
    sync_.fontSize = 13.0f;
    tempo_.usedFn = [&c = ctx] { return c.value(-1, syd::host::kEchoSync) == 0; };
    division_.usedFn = [&c = ctx] { return c.value(-1, syd::host::kEchoSync) != 0; };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &save_, &random_, &undo_, &redo_, &sync_, &division_,
                                                                         &tempo_, &midiIn_, &master_, &readout_ })
        addAndMakeVisible(c);
    for (int ch = 0; ch < PP::kChannels; ++ch)
    {
        columns_.push_back(std::make_unique<KitColumn>(ctx, actions, ch));
        addAndMakeVisible(*columns_.back());
    }
}

void KitPage::resized()
{
    save_.setBounds(28, 18, 200, 18);
    random_.setBounds(28, 49, 200, 18);
    undo_.setBounds(28, 80, undo_.preferredWidth(), 18);
    redo_.setBounds(undo_.getRight() + 16, 80, redo_.preferredWidth(), 18);
    sync_.setBounds(72, 109, sync_.preferredWidth(), 20);
    division_.setBounds(sync_.getRight() + 10, 110, 44, 18);
    tempo_.setBounds(division_.getRight() + 6, 110, 70, 18);
    midiIn_.setBounds(28, 142, 204, 18);
    readout_.setBounds(28, getHeight() - 32 - 135, 204, 135); // ends with the columns
    master_.setBounds(28, readout_.getY() - 14 - MasterPanel::kHeight, MasterPanel::kWidth, MasterPanel::kHeight);
    const float w = (kDesignWidth - 260.0f) / 6.0f;
    for (size_t i = 0; i < columns_.size(); ++i)
    {
        const int x0 = 260 + juce::roundToInt(w * float(i)), x1 = 260 + juce::roundToInt(w * float(i + 1));
        columns_[i]->setBounds(x0, 2, x1 - x0, getHeight() - 34);
    }
}

void KitPage::paint(juce::Graphics& g)
{
    g.setColour(theme::current().ink);
    g.fillRect(0, 0, getWidth(), 2);
    g.setColour(theme::current().secondary);
    drawText(g, "ECHO", { 28.0f, 110.0f, 44.0f, 18.0f }, label(14.0f));
    g.setColour(theme::current().secondary.withAlpha(0.6f));
    drawText(g, kDot, { float(undo_.getRight()), 80.0f, 16.0f, 18.0f }, label(14.0f), juce::Justification::centred);
}

void KitPage::refresh()
{
    readout_.refresh();
    master_.refresh();
    midiIn_.refresh();
    undo_.refresh();
    redo_.refresh();
    for (auto& c : columns_)
        c->refresh();
}

void KitPage::startRename(int ch)
{
    if (ch >= 0 && ch < int(columns_.size()))
        columns_[size_t(ch)]->startRename();
}

//==============================================================================
LabelledSegments::LabelledSegments(Context& ctx, int ch, int target, std::vector<Segments::Seg> segs, juce::String l, bool top)
    : segments(ctx, ch, target, std::move(segs)), label(std::move(l)), labelOnTop(top)
{
    addAndMakeVisible(segments);
    setInterceptsMouseClicks(false, true);
}

void LabelledSegments::resized()
{
    const int w = juce::jmin(getWidth(), segments.preferredWidth());
    if (labelOnTop)
        segments.setBounds(0, 18, w, Segments::kHeight);
    else
        segments.setBounds((getWidth() - w) / 2, 15, w, Segments::kHeight);
}

void LabelledSegments::paint(juce::Graphics& g)
{
    g.setColour(theme::current().secondary);
    if (labelOnTop)
        drawText(g, label, { 0.0f, 0.0f, float(getWidth()), labelSize + 3.0f }, ui::label(labelSize));
    else
        drawText(g, label, { 0.0f, 58.0f, float(getWidth()), 15.0f }, ui::label(12.0f), juce::Justification::centred);
}

//==============================================================================
ChannelPage::ChannelPage(Context& ctx, Actions& actions, int ch)
    : ctx_(ctx), actions_(actions), ch_(ch), save_("Save sound"), presets_("Browse sounds"), random_(PP::kSingle ? "Random sound" : "Random channel"),
      copy_("Copy"), paste_("Paste"), undo_("Undo"), redo_("Redo"), master_(ctx), readout_(ctx), wave_(ctx, ch),
      echoSync_(ctx, -1, syd::host::kEchoSync, "SYNC"), echoDivision_(ctx, -1, syd::host::kEchoDivision),
      echoTempo_(ctx, -1, syd::host::kEchoTempo), tone_(ctx, ch),
      noise_(ctx, ch), filterCurve_(ctx, ch)
{
    auto& proc = ctx.proc;
    if (!PP::kSingle)
    {
        mute_ = std::make_unique<ToggleBox>(ctx, ch, syd::host::kMute, "M");
        solo_ = std::make_unique<ToggleBox>(ctx, ch, syd::host::kSolo, "S");
        addAndMakeVisible(*mute_);
        addAndMakeVisible(*solo_);
        setup_.push_back(std::make_unique<SetupRow>(
            "MIDI NOTE", "MIDI note that plays this channel", [&proc, ch] { return proc.setup(PP::kMidiNote, ch); },
            [&proc, ch](int v) { proc.setSetup(PP::kMidiNote, ch, v); },
            [](int v) { return uitext::noteName(v) + " " + kDot + " " + juce::String(v); }, 0, 127, 36 + ch));
        setup_.back()->extraMenu = [&proc, ch](juce::PopupMenu& m)
        { m.addItem("Learn from the next note", [&proc, ch] { proc.armLearn(ch); }); };
        learn_ = std::make_unique<ActionText>("Learn", [&proc, ch] { proc.armLearn(proc.learnChannel() == ch ? -1 : ch); });
        learn_->fontSize = 12.0f;
        learn_->semiBold = true;
        learn_->setTooltip("The next note that comes in becomes this channel's note");
    }
    setup_.push_back(std::make_unique<SetupRow>(
        "VELOCITY", "Velocity curve", [&proc, ch] { return proc.setup(PP::kVelocityCurve, ch); },
        [&proc, ch](int v) { proc.undoable([&] { proc.setSetup(PP::kVelocityCurve, ch, v); }); },
        [](int v) { return juce::String(kVelocityCurves[juce::jlimit(0, 5, v)]); }, 0, 5, 0));
    setup_.push_back(std::make_unique<SetupRow>(
        "CHROMATIC", "Chromatic: every note on its MIDI channel plays this sound at the note's pitch",
        [&proc, ch] { return proc.setup(PP::kChromatic, ch); }, [&proc, ch](int v) { proc.setSetup(PP::kChromatic, ch, v); },
        [](int v) { return juce::String(v != 0 ? "ON" : "OFF"); }, 0, 1, 0));
    // Syd Drums Single plays every note on every MIDI channel, so it has no chromatic MIDI channel.
    if (!PP::kSingle)
        setup_.push_back(std::make_unique<SetupRow>(
        "CHROMATIC CH", "MIDI channel for chromatic mode", [&proc, ch] { return proc.setup(PP::kChromaticChannel, ch); },
        [&proc, ch](int v) { proc.setSetup(PP::kChromaticChannel, ch, v); }, [](int v) { return juce::String(v); }, 1, 16, ch + 1));
    if (!PP::kSingle)
        setup_.push_back(std::make_unique<SetupRow>(
            "OUTPUT", "Output: MAIN, or its own stereo output (the channel then leaves the main mix)",
            [&proc, ch] { return proc.setup(PP::kOutput, ch); }, [&proc, ch](int v) { proc.setSetup(PP::kOutput, ch, v); },
            [](int v) { return v == 0 ? juce::String("MAIN") : "OUT " + juce::String(v); }, 0, 6, 0));
    for (auto& s : setup_)
        addAndMakeVisible(*s);
    if (learn_ != nullptr)
        addAndMakeVisible(*learn_);

    save_.onClick = [this] { actions_.saveSound(); };
    save_.setTooltip("Store the sound and the master effects as a USER sound");
    presets_.onClick = [this] { actions_.channelPresetMenu(ch_, &presets_); };
    presets_.setTooltip(PP::kSingle ? "Hear the sounds and load one" : "Hear single sounds and load one into this channel");
    random_.onClick = [this] { actions_.randomChannel(ch_); };
    copy_.onClick = [this] { actions_.copyChannel(ch_); };
    paste_.onClick = [this] { actions_.pasteChannel(ch_); };
    undo_.onClick = [&proc] { proc.undo(); };
    redo_.onClick = [&proc] { proc.redo(); };
    undo_.enabledFn = [&proc] { return proc.canUndo(); };
    redo_.enabledFn = [&proc] { return proc.canRedo(); };
    random_.setTooltip("A new sound drawn from the factory sounds; Level and Pan stay. Undo goes back");
    copy_.setTooltip("Copy this channel's sound");
    paste_.setTooltip("Paste a copied channel sound here, also from another kit or instance");
    for (auto* a : { &save_, &presets_, &random_, &copy_, &paste_, &undo_, &redo_ })
    {
        a->colour = &Palette::ink;
        addAndMakeVisible(*a);
    }
    save_.setVisible(PP::kSingle); // Syd Drums saves whole kits on the KIT page
    addAndMakeVisible(master_);
    addAndMakeVisible(readout_);

    // TONE
    addAndMakeVisible(wave_);
    knob(int(P::TonePitch));
    knob(int(P::ToneBend)).bipolar = true;
    knob(int(P::ToneBendTime));
    for (const P p : { P::ToneSpectra, P::ToneTimbre, P::ToneTimbEnv, P::ToneTimbDec })
    {
        auto& k = knob(int(p));
        k.labelFn = [&ctx, ch, p] { return uitext::toneLabel(int(p), ctx.value(ch, int(P::ToneWave))); };
        k.usedFn = [&ctx, ch, p] { return uitext::toneUsed(int(p), ctx.value(ch, int(P::ToneWave))); };
    }
    knob(int(P::ToneDecay));
    knob(int(P::ToneDecLo));
    knob(int(P::TonePunch));
    segs_.push_back(std::make_unique<LabelledSegments>(ctx, ch, int(P::ToneDecayType),
                                                       std::vector<Segments::Seg> { { "EXP", 0, 0 }, { "LIN", 1, 1 } }, "DECAY TYPE", false));
    // MIX
    auto& mix = knob(int(P::Mix), 84.0f);
    mix.label = "TONE " + kDot + " NOISE";
    // NOISE
    filter_ = std::make_unique<Segments>(ctx, ch, int(P::NoiseFilterType),
                                         std::vector<Segments::Seg> { { "LP12", 0, 0 }, { "LP24", 1, 1 }, { "BP6", 2, 2 }, { "BP12", 3, 3 },
                                                                      { "HP12", 4, 4 }, { "HP24", 5, 5 }, { "HPHC", 6, 6 } });
    addAndMakeVisible(*filter_);
    knob(int(P::NoiseFilterFreq));
    knob(int(P::NoiseFilterRes));
    knob(int(P::NoiseFilterEnv)).bipolar = true;
    knob(int(P::NoiseAttack)).labelFn = [&ctx, ch] { return ctx.value(ch, int(P::NoiseAtkMode)) == 0 ? "ATTACK" : "RATE"; };
    knob(int(P::NoiseDecay));
    knob(int(P::NoiseDecLo));
    segs_.push_back(std::make_unique<LabelledSegments>(
        ctx, ch, int(P::NoiseAtkMode),
        std::vector<Segments::Seg> { { "AD", 0, 0 }, { "LFO1", 1, 1 }, { "LFO2", 2, 2 }, { "LFO3", 3, 3 }, { "CLAP", 4, 12 } }, "MODE", true));
    segs_.back()->segments.setPadding(14.0f);
    segs_.push_back(std::make_unique<LabelledSegments>(
        ctx, ch, int(P::NoiseDecayType), std::vector<Segments::Seg> { { "EXP", 0, 0 }, { "LIN", 1, 1 }, { "GATE", 2, 2 } }, "DECAY TYPE", true));
    // CLICK, DIST, EQ, ECHO, OUTPUT
    knob(int(P::ClickLevel));
    knob(int(P::ClickType));
    dist_ = std::make_unique<Segments>(ctx, ch, int(P::DistType),
                                       std::vector<Segments::Seg> { { "DRIVE", 0, 0 }, { "S&H", 1, 1 }, { "RING", 2, 2 } });
    addAndMakeVisible(*dist_);
    knob(int(P::DistAmount));
    knob(int(P::EqFreq));
    knob(int(P::EqGain)).bipolar = true;
    knob(int(P::EchoFeedback));
    knob(int(P::EchoAmount));
    echoSync_.fontSize = 14.0f;
    echoDivision_.fontSize = echoTempo_.fontSize = 16.0f;
    echoDivision_.usedFn = [&ctx] { return ctx.value(-1, syd::host::kEchoSync) != 0; };
    echoTempo_.usedFn = [&ctx] { return ctx.value(-1, syd::host::kEchoSync) == 0; };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &echoSync_, &echoDivision_, &echoTempo_ })
        addAndMakeVisible(c);
    knob(int(P::Level));
    knob(int(P::Pan)).bipolar = true;
    segs_.push_back(std::make_unique<LabelledSegments>(ctx, ch, int(P::MuteGroup),
                                                       std::vector<Segments::Seg> { { "OFF", 0, 0 }, { "ON", 1, 1 } }, "MUTE GROUP", true));
    for (auto& s : segs_)
        addAndMakeVisible(*s);
    addAndMakeVisible(tone_);
    addAndMakeVisible(noise_);
    addAndMakeVisible(filterCurve_);
}

Knob& ChannelPage::knob(int target, float diameter)
{
    knobs_.push_back(std::make_unique<Knob>(ctx_, ch_, target, diameter));
    addAndMakeVisible(*knobs_.back());
    return *knobs_.back();
}

void ChannelPage::resized()
{
    auto find = [this](int target) -> Knob&
    {
        for (auto& k : knobs_)
            if (k->target() == target)
                return *k;
        jassertfalse;
        return *knobs_.front();
    };
    auto segFor = [this](int target) -> LabelledSegments&
    {
        for (auto& s : segs_)
            if (s->segments.target() == target)
                return *s;
        jassertfalse;
        return *segs_.front();
    };

    // side
    int y = PP::kSingle ? 22 : 172;
    if (mute_ != nullptr)
    {
        mute_->setBounds(28, y, mute_->preferredWidth() + 2, 20);
        solo_->setBounds(mute_->getRight() + 6, y, solo_->preferredWidth() + 2, 20);
    }
    y = PP::kSingle ? 176 : 212;
    for (auto& s : setup_)
    {
        s->setBounds(28, y, 204, 18);
        y += 22;
    }
    if (learn_ != nullptr)
        learn_->setBounds(108, setup_.front()->getY(), learn_->preferredWidth() + 4, 18);
    // a little tighter in Syd Drums, so the master effects with their switch fit below
    const int pitch = PP::kSingle ? 24 : 22;
    y += PP::kSingle ? 14 : 10;
    if (PP::kSingle)
    {
        save_.setBounds(28, y, save_.preferredWidth(), 18);
        y += pitch;
    }
    presets_.setBounds(28, y, presets_.preferredWidth(), 18);
    y += pitch;
    random_.setBounds(28, y, random_.preferredWidth(), 18);
    y += pitch;
    copy_.setBounds(28, y, copy_.preferredWidth(), 18);
    paste_.setBounds(copy_.getRight() + 16, y, paste_.preferredWidth(), 18);
    y += pitch;
    undo_.setBounds(28, y, undo_.preferredWidth(), 18);
    redo_.setBounds(undo_.getRight() + 16, y, redo_.preferredWidth(), 18);
    readout_.setBounds(28, 680, 204, 78);
    master_.setBounds(28, readout_.getY() - 14 - MasterPanel::kHeight, MasterPanel::kWidth, MasterPanel::kHeight);

    // TONE (x 260..860, y 2..442)
    wave_.setBounds(278, 43, 563, 42);
    const P row1[] = { P::TonePitch, P::ToneBend, P::ToneBendTime, P::ToneSpectra, P::ToneTimbre, P::ToneTimbEnv };
    const P row2[] = { P::ToneTimbDec, P::ToneDecay, P::ToneDecLo, P::TonePunch };
    for (int i = 0; i < 6; ++i)
        find(int(row1[i])).setBounds(278 + juce::roundToInt(94.8f * float(i)), 99, 90, 93);
    for (int i = 0; i < 4; ++i)
        find(int(row2[i])).setBounds(278 + juce::roundToInt(94.8f * float(i)), 196, 90, 93);
    segFor(int(P::ToneDecayType)).setBounds(278 + juce::roundToInt(94.8f * 4.0f), 196, 90, 93);
    tone_.setBounds(278, 304, 563, 124);

    // MIX (860..990)
    find(int(P::Mix)).setBounds(865, 156, 120, 124);

    // NOISE (990..1440)
    filter_->setBounds(1008, 43, filter_->preferredWidth(), Segments::kHeight);
    const P n1[] = { P::NoiseFilterFreq, P::NoiseFilterRes, P::NoiseFilterEnv, P::NoiseAttack };
    for (int i = 0; i < 4; ++i)
        find(int(n1[i])).setBounds(1008 + 96 * i, 80, 90, 93);
    find(int(P::NoiseDecay)).setBounds(1008, 177, 90, 93);
    find(int(P::NoiseDecLo)).setBounds(1104, 177, 90, 93);
    segFor(int(P::NoiseAtkMode)).setBounds(1206, 177, 216, 44);
    segFor(int(P::NoiseDecayType)).setBounds(1206, 227, 216, 44);
    noise_.setBounds(1008, 304, 222, 124);
    filterCurve_.setBounds(1244, 304, 178, 124);

    // bottom row (y 442..762): CLICK, DIST, EQ, ECHO, OUTPUT at 1 : 1.25 : 1 : 1 : 1.25
    const float unit = 1180.0f / 5.5f;
    const float bx[] = { 260.0f, 260.0f + unit, 260.0f + 2.25f * unit, 260.0f + 3.25f * unit, 260.0f + 4.25f * unit };
    auto x = [&](int i) { return juce::roundToInt(bx[i]) + 18; };
    // larger type here (14 / 16): these sections have the room
    const P lower[] = { P::ClickLevel, P::ClickType, P::DistAmount, P::EqFreq, P::EqGain, P::EchoFeedback, P::EchoAmount, P::Level, P::Pan };
    for (const P p : lower)
    {
        auto& k = find(int(p));
        k.diameter = 58.0f;
        k.setLarge();
    }
    const int kh = find(int(P::Level)).preferredHeight(), r1 = 480, r2 = 608;
    find(int(P::ClickLevel)).setBounds(x(0), r1, 100, kh);
    find(int(P::ClickType)).setBounds(x(0), r2, 100, kh);
    dist_->fontSize = 14.0f;
    dist_->setPadding(20.0f);
    dist_->setBounds(x(1), 484, dist_->preferredWidth(), Segments::kHeight + 2);
    find(int(P::DistAmount)).setBounds(x(1), 530, 100, kh);
    find(int(P::EqFreq)).setBounds(x(2), r1, 100, kh);
    find(int(P::EqGain)).setBounds(x(2), r2, 100, kh);
    // ECHO: Feedback and Amount side by side, the global tempo settings below
    find(int(P::EchoFeedback)).setBounds(x(3), r1, 86, kh);
    find(int(P::EchoAmount)).setBounds(x(3) + 92, r1, 86, kh);
    echoSync_.setBounds(x(3), r2 + 26, echoSync_.preferredWidth(), 24);
    echoDivision_.setBounds(echoSync_.getRight() + 8, r2 + 29, 48, 20);
    echoTempo_.setBounds(echoDivision_.getRight() + 6, r2 + 29, 70, 20);
    find(int(P::Level)).setBounds(x(4), r1, 110, kh);
    find(int(P::Pan)).setBounds(x(4) + 120, r1, 100, kh);
    auto& group = segFor(int(P::MuteGroup));
    group.labelSize = 14.0f;
    group.segments.fontSize = 14.0f;
    group.segments.setPadding(22.0f);
    group.setBounds(x(4), r2 + 8, 140, 48);
}

void ChannelPage::block(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, const juce::String& note) const
{
    g.setColour(theme::current().hairline);
    g.fillRect(r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
    g.fillRect(r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
    const auto t = r.reduced(18.0f, 14.0f).withHeight(14.0f);
    g.setColour(theme::current().ink);
    drawText(g, title, t, display(13.0f, 0.08f));
    if (note.isNotEmpty())
    {
        g.setColour(theme::current().secondary);
        drawText(g, note, t.withTrimmedLeft(80.0f), label(15.0f, true, 0.06f), juce::Justification::centredRight);
    }
}

void ChannelPage::paint(juce::Graphics& g)
{
    const bool muted = ctx_.muted(ch_);
    g.fillAll(muted ? theme::current().mutedGround : theme::current().ground);
    g.setColour(theme::current().ink);
    g.fillRect(0, 0, getWidth(), 2);
    g.setColour(theme::current().hairline);
    g.fillRect(259, 2, 1, getHeight() - 2);

    // side: the channel name, or the wave when it has none
    auto name = ctx_.proc.channelName(ch_).toUpperCase();
    if (name.isEmpty())
        name = waveNameOf(ctx_, ch_);
    if (ctx_.hitLit(ch_)) // a hit lights the top edge of the side column, as on the KIT page
    {
        g.setColour(theme::current().ink);
        g.fillRect(0, 2, 259, 6);
    }
    if (!PP::kSingle)
    {
        drawNumeral(g, juce::String(ch_ + 1), 24.0f, 124.0f, 120.0f, muted ? theme::current().mutedNumeral : theme::current().ink);
        if (const auto tag = ctx_.tag(ch_); tag.isNotEmpty())
            drawTag(g, { float(solo_->getRight() + 6), float(solo_->getY() + 1), tagWidth(tag), 18.0f }, tag,
                    muted ? theme::current().mutedGround : theme::current().ground, tag != "SILENT");
    }
    else
    {
        // Syd Drums Single: the wave code set large in the numeral's place
        const auto code = uitext::waveCode(ctx_.value(ch_, int(P::ToneWave)));
        float px = 120.0f;
        while (px > 48.0f && textWidth(display(px, -0.02f), code) > 210.0f)
            px -= 4.0f;
        drawNumeral(g, code, 24.0f, 124.0f, px, theme::current().ink);
    }
    g.setColour(theme::current().ink);
    drawText(g, name, nameArea(), label(24.0f, true, 0.08f));
    g.setColour(theme::current().secondary.withAlpha(0.6f));
    drawText(g, kDot, { float(copy_.getRight()), float(copy_.getY()), 16.0f, 18.0f }, label(14.0f), juce::Justification::centred);
    drawText(g, kDot, { float(undo_.getRight()), float(undo_.getY()), 16.0f, 18.0f }, label(14.0f), juce::Justification::centred);

    // blocks
    block(g, { 260.0f, 2.0f, 600.0f, 440.0f }, "TONE", "BODY OF THE SOUND");
    {
        const juce::Rectangle<float> r { 860.0f, 2.0f, 130.0f, 440.0f };
        g.setColour(theme::current().hairline);
        g.fillRect(r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
        g.fillRect(r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
        g.setColour(theme::current().ink);
        drawText(g, "MIX", { r.getX(), 128.0f, r.getWidth(), 16.0f }, display(13.0f, 0.08f), juce::Justification::centred);
    }
    block(g, { 990.0f, 2.0f, 450.0f, 440.0f }, "NOISE", "SNARE WIRES, HATS, CLAPS");
    const float unit = 1180.0f / 5.5f;
    const float w[] = { unit, 1.25f * unit, unit, unit, 1.25f * unit };
    const char* const titles[] = { "CLICK", "DIST", "EQ", "ECHO", "OUTPUT" };
    float x = 260.0f;
    for (int i = 0; i < 5; ++i)
    {
        block(g, { x, 442.0f, w[i] + (i == 4 ? 1.0f : 0.0f), 321.0f }, titles[i], {});
        x += w[i];
    }
    // the echo tempo is one setting for the whole kit (decision 17)
    g.setColour(theme::current().secondary);
    drawText(g, "TEMPO " + kDot + " ALL CHANNELS", { float(echoSync_.getX()), float(echoSync_.getY() - 26), 180.0f, 17.0f }, label(14.0f));
}

void ChannelPage::refresh()
{
    readout_.refresh();
    master_.refresh();
    tone_.refresh();
    noise_.refresh();
    filterCurve_.refresh();
    for (auto& s : setup_)
        s->refresh();
    if (learn_ != nullptr)
    {
        const bool armed = ctx_.proc.learnChannel() == ch_;
        const juce::String t = armed ? "Waiting" : "Learn";
        if (learn_->text != t)
        {
            learn_->text = t;
            learn_->colour = armed ? &Palette::ink : &Palette::secondary;
            learn_->setBounds(learn_->getX(), learn_->getY(), learn_->preferredWidth() + 4, 18);
            learn_->repaint();
        }
    }
    undo_.refresh();
    redo_.refresh();
    const bool m = ctx_.muted(ch_);
    const auto n = ctx_.proc.channelName(ch_) + "|" + waveNameOf(ctx_, ch_) + ctx_.tag(ch_);
    const bool lit = ctx_.hitLit(ch_);
    if (lit != shownLit_)
    {
        shownLit_ = lit;
        repaint(0, 2, 259, 6); // only the hit light along the top of the side column
    }
    if (m != shownMuted_ || n != shownName_)
    {
        shownMuted_ = m;
        shownName_ = n;
        repaint();
    }
}

void ChannelPage::mouseUp(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && !e.mouseWasDraggedSinceMouseDown() && nameArea().contains(e.position) && !entry_.isOpen())
        actions_.channelMenu(ch_, this);
}

void ChannelPage::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (!e.mods.isPopupMenu() && nameArea().contains(e.position))
        startRename();
}

void ChannelPage::startRename() { entry_.open(*this, nameArea().toNearestInt().expanded(4, 2), 24.0f, ctx_, ch_); }

juce::String ChannelPage::getTooltip()
{
    if (nameArea().contains(getMouseXYRelative().toFloat()))
        return "Double-click to rename the channel";
    return {};
}

//==============================================================================
LinkText::LinkText() { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

void LinkText::paint(juce::Graphics& g)
{
    g.setColour(isMouseOver() ? theme::current().ink : theme::current().secondary);
    drawText(g, "lloydstellar.nl", getLocalBounds().toFloat(), label(14.0f, false, 0.08f), juce::Justification::centredRight);
}

void LinkText::mouseUp(const juce::MouseEvent& e)
{
    if (!e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
        juce::URL("https://lloydstellar.nl").launchInDefaultBrowser();
}
} // namespace ui
