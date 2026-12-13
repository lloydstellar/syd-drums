#include "Drawings.h"

#include "ParamSpec.h"

#include <cmath>
#include <complex>
#include <functional>
#include <limits>

namespace ui
{
namespace
{
using P = syd::Param;
using HL = syd::HitLevels;
constexpr double kFs = 38085.9375;
constexpr float kFloorDb = -60.0f;
constexpr int kSoftVelocity = 40; // Dec Lo has fully taken over (envelopes.md 3)

// the frame shared by the three drawings: top rule, caption at the top right, plot area, a strip
// for the axis labels at the bottom
struct Frame
{
    juce::Rectangle<float> plot, labels;
};

Frame drawFrame(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& caption)
{
    const auto& t = theme::current();
    g.setColour(t.hairline);
    g.fillRect(r.removeFromTop(1.0f));
    g.setColour(t.secondary);
    drawText(g, caption, r.withHeight(19.0f).withTrimmedTop(4.0f), label(12.0f), juce::Justification::topRight);
    Frame f;
    f.labels = r.removeFromBottom(15.0f);
    f.plot = r.withTrimmedTop(22.0f).withTrimmedBottom(2.0f);
    return f;
}

juce::Colour gridColour() { return theme::current().ink.withAlpha(0.14f); }

// a label under a vertical grid line, kept inside the drawing
void axisLabel(juce::Graphics& g, const Frame& f, float x, const juce::String& text)
{
    const auto font = label(11.5f);
    const float w = textWidth(font, text) + 2.0f;
    const float left = juce::jlimit(f.labels.getX(), f.labels.getRight() - w, x - w * 0.5f);
    drawText(g, text, { left, f.labels.getY() + 1.0f, w, f.labels.getHeight() - 1.0f }, font, juce::Justification::centred);
}

// the level grid of a level drawing: -20 and -40 dB, labelled at the right end
void levelGrid(juce::Graphics& g, const Frame& f)
{
    for (const float db : { -20.0f, -40.0f })
    {
        const float y = f.plot.getY() + f.plot.getHeight() * db / kFloorDb;
        g.setColour(gridColour());
        g.fillRect(f.plot.getX(), std::round(y), f.plot.getWidth(), 1.0f);
        g.setColour(theme::current().secondary);
        drawText(g, juce::String(juce::roundToInt(db)) + " DB", { f.plot.getRight() - 40.0f, std::round(y) - 14.0f, 40.0f, 13.0f },
                 label(11.5f), juce::Justification::bottomRight);
    }
    g.setColour(gridColour());
    g.fillRect(f.plot.getX(), f.plot.getBottom(), f.plot.getWidth(), 1.0f);
}

float timeX(const juce::Rectangle<float>& plot, double seconds)
{
    const double u = std::log(juce::jmax(seconds, HL::kStart) / HL::kStart) / std::log(HL::kEnd / HL::kStart);
    return plot.getX() + plot.getWidth() * float(juce::jlimit(0.0, 1.0, u));
}

float pointX(const juce::Rectangle<float>& plot, int k) { return plot.getX() + plot.getWidth() * (float(k) + 0.5f) / float(HL::kPoints); }

float levelY(const juce::Rectangle<float>& plot, float db)
{
    return plot.getY() + plot.getHeight() * juce::jlimit(0.0f, 1.0f, db / kFloorDb);
}

// The curve through the points with a value, up to the last one above the floor. extendLeft:
// from the left edge at the first value (the tone's first crest comes a quarter cycle in).
juce::Path levelPath(const juce::Rectangle<float>& plot, const std::vector<float>& db, bool extendLeft)
{
    int last = -1;
    for (int k = 0; k < int(db.size()); ++k)
        if (!std::isnan(db[size_t(k)]) && db[size_t(k)] > kFloorDb)
            last = k;
    juce::Path p;
    bool started = false;
    for (int k = 0; k < int(db.size()); ++k)
    {
        const float v = db[size_t(k)];
        if (std::isnan(v))
            continue;
        const juce::Point<float> pt { pointX(plot, k), levelY(plot, std::isinf(v) ? kFloorDb : v) };
        if (!started)
        {
            p.startNewSubPath(extendLeft ? juce::Point<float>(plot.getX(), pt.y) : pt);
            if (extendLeft)
                p.lineTo(pt);
        }
        else
            p.lineTo(pt);
        started = true;
        if (k > last)
            break; // the first point after the last one above the floor
    }
    return p;
}

// The level at a time, for the decay mark: the highest value within a few points, so an LFO
// that dips to silence between its cycles is marked on its peaks.
float levelAt(const std::vector<float>& db, double seconds)
{
    const double u = std::log(juce::jmax(seconds, HL::kStart) / HL::kStart) / std::log(HL::kEnd / HL::kStart);
    const int k = juce::jlimit(0, HL::kPoints - 1, int(u * HL::kPoints));
    float best = -std::numeric_limits<float>::infinity();
    for (int j = juce::jmax(0, k - 3); j <= juce::jmin(HL::kPoints - 1, k + 3); ++j)
        if (!std::isnan(db[size_t(j)]))
            best = juce::jmax(best, db[size_t(j)]);
    return best;
}

// The curve's y at x (the floor after its end), for keeping a mark's label off the line.
float levelYAt(const juce::Rectangle<float>& plot, const std::vector<float>& db, float x)
{
    const float u = (x - plot.getX()) / plot.getWidth() * float(HL::kPoints) - 0.5f;
    int left = -1, right = -1;
    for (int k = 0; k < int(db.size()); ++k)
    {
        if (std::isnan(db[size_t(k)]))
            continue;
        if (float(k) <= u)
            left = k;
        else
        {
            right = k;
            break;
        }
    }
    auto y = [&](int k) { return levelY(plot, std::isfinite(db[size_t(k)]) ? db[size_t(k)] : kFloorDb); };
    if (left < 0)
        return right < 0 ? plot.getBottom() : y(right);
    if (right < 0)
        return y(left);
    const float f = (u - float(left)) / float(right - left);
    return y(left) + f * (y(right) - y(left));
}

// A value marked on a curve: a 2 x 10 tick, and the text beside it on the first side where it
// stays clear of the line (above right, above left, below right, below left).
void drawMark(juce::Graphics& g, const juce::Rectangle<float>& plot, juce::Point<float> at, const juce::String& text,
              const std::function<float(float)>& curveY, float alpha = 1.0f)
{
    g.setColour(theme::current().ink.withAlpha(alpha));
    g.fillRect(juce::Rectangle<float>(2.0f, 10.0f).withCentre(at));
    const auto font = label(12.0f, true);
    const float w = textWidth(font, text) + 2.0f, h = 14.0f;
    const juce::Point<float> offsets[] = { { 6.0f, -19.0f }, { -6.0f - w, -19.0f }, { 6.0f, 5.0f }, { -6.0f - w, 5.0f } };
    juce::Rectangle<float> chosen;
    for (const auto& o : offsets)
    {
        juce::Rectangle<float> r { at.x + o.x, at.y + o.y, w, h };
        r.setX(juce::jlimit(plot.getX(), plot.getRight() - w, r.getX()));
        r.setY(juce::jlimit(plot.getY(), plot.getBottom() - h, r.getY()));
        if (chosen.isEmpty())
            chosen = r;
        bool clear = true;
        for (float x = r.getX() - 2.0f; clear && x <= r.getRight() + 2.0f; x += 2.0f)
        {
            const float cy = curveY(x);
            clear = cy > r.getBottom() + 3.0f || cy < r.getY() - 3.0f;
        }
        if (clear)
        {
            chosen = r;
            break;
        }
    }
    drawText(g, text, chosen, font);
}

// Levels in dB relative to `peak`. Points after `end` (the part went silent) are silent.
std::vector<float> toDb(const std::vector<double>& v, const std::vector<bool>& filled, double end, double peak)
{
    std::vector<float> out(v.size(), std::numeric_limits<float>::quiet_NaN());
    for (size_t k = 0; k < v.size(); ++k)
    {
        if (HL::time(int(k)) > end || peak <= 0.0)
            out[k] = -std::numeric_limits<float>::infinity();
        else if (filled[k])
            out[k] = v[k] > 0.0 ? float(20.0 * std::log10(v[k] / peak)) : -std::numeric_limits<float>::infinity();
    }
    return out;
}

// The tone's crests come one cycle apart; a noisy wave (cymbals, some FM) has crests of very
// different heights close together. Two passes over the crests, each within 8 % of a crest's
// time (at least 1 ms) either side, make that jitter into a calm line without moving the sparse crests of a low
// drum: the largest crest first (the upper edge, no notches), then the mean of those in dB,
// weighted towards the crest itself.
std::vector<double> smoothCrests(const std::vector<double>& v, const std::vector<bool>& filled)
{
    constexpr double kSpan = 1.08, kMinHalf = 0.001;
    auto window = [&](size_t k, auto&& fn)
    {
        const double t = HL::time(int(k));
        const double lo = std::min(t / kSpan, t - kMinHalf), hi = std::max(t * kSpan, t + kMinHalf);
        for (size_t j = k; j-- > 0 && HL::time(int(j)) >= lo;)
            if (filled[j])
                fn(j, (t - HL::time(int(j))) / (t - lo));
        for (size_t j = k + 1; j < v.size() && HL::time(int(j)) <= hi; ++j)
            if (filled[j])
                fn(j, (HL::time(int(j)) - t) / (hi - t));
    };
    std::vector<double> top(v.size(), 0.0), out(v.size(), 0.0);
    for (size_t k = 0; k < v.size(); ++k)
        if (filled[k])
        {
            double m = v[k];
            window(k, [&](size_t j, double) { m = std::max(m, v[j]); });
            top[k] = m;
        }
    for (size_t k = 0; k < v.size(); ++k)
    {
        if (!filled[k] || top[k] <= 0.0)
            continue;
        double sum = std::log(top[k]), weight = 1.0;
        window(k, [&](size_t j, double d)
        {
            if (top[j] <= 0.0)
                return;
            const double w = 1.0 - std::abs(d); // triangle, 1 at the crest, 0 at the window's edge
            sum += w * std::log(top[j]);
            weight += w;
        });
        out[k] = std::exp(sum / weight);
    }
    return out;
}
} // namespace

//==============================================================================
HitAnalyser::HitAnalyser() : juce::Thread("Syd Drums levels") { startThread(juce::Thread::Priority::low); }

HitAnalyser::~HitAnalyser()
{
    signalThreadShouldExit();
    notify();
    stopThread(4000);
}

syd::ChannelParams HitAnalyser::levelSound(Context& ctx, int ch)
{
    syd::ChannelParams s;
    for (int i = 0; i < syd::kNumStoredParams; ++i)
        if (auto* p = ctx.param(ch, i))
            s.v[size_t(i)] = Context::value(p);
    const syd::ChannelParams init;
    for (const P p : { P::Mix, P::NoiseFilterType, P::NoiseFilterFreq, P::NoiseFilterRes, P::NoiseFilterEnv, P::ClickLevel, P::ClickType,
                       P::DistAmount, P::DistType, P::EqFreq, P::EqGain, P::EchoFeedback, P::EchoAmount, P::Level, P::Pan, P::MuteGroup })
        s[p] = init[p];
    s[P::Mix] = 20;        // both parts at full gain (noise.md 5.2)
    s[P::EchoAmount] = 0;  // one hit, no repeats
    s[P::EchoFeedback] = 0;
    return s;
}

std::shared_ptr<const HitAnalyser::Result> HitAnalyser::get(int ch, const syd::ChannelParams& sound)
{
    if (ch < 0 || ch >= 6)
        return {};
    const juce::ScopedLock sl(lock_);
    if (!askedAny_[size_t(ch)] || asked_[size_t(ch)].v != sound.v)
    {
        asked_[size_t(ch)] = sound;
        askedAny_[size_t(ch)] = true;
        if (results_[size_t(ch)] == nullptr || results_[size_t(ch)]->sound.v != sound.v)
        {
            pendingCh_ = ch;
            pendingSound_ = sound;
            notify();
        }
    }
    return results_[size_t(ch)];
}

bool HitAnalyser::waitUntilIdle(int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + juce::uint32(timeoutMs);
    for (;;)
    {
        {
            const juce::ScopedLock sl(lock_);
            if (pendingCh_ < 0 && !busy_.load())
                return true;
        }
        if (juce::Time::getMillisecondCounter() > end)
            return false;
        juce::Thread::sleep(5);
    }
}

std::shared_ptr<HitAnalyser::Result> HitAnalyser::analyse(const syd::ChannelParams& sound, const std::function<bool()>& abort)
{
    HL hard, soft;
    if (!syd::renderHitLevels(sound, 127, hard, abort))
        return {};
    const bool toneSoft = sound[P::ToneDecLo] > 0, noiseSoft = sound[P::NoiseDecLo] > 0;
    if ((toneSoft || noiseSoft) && !syd::renderHitLevels(sound, kSoftVelocity, soft, abort))
        return {};
    auto r = std::make_shared<Result>();
    r->sound = sound;
    const auto toneHard = smoothCrests(hard.tone, hard.toneFilled);
    double tonePeak = 0, noisePeak = 0;
    for (size_t k = 0; k < toneHard.size(); ++k)
    {
        tonePeak = std::max(tonePeak, toneHard[k]);
        noisePeak = std::max(noisePeak, hard.noise[k]);
    }
    r->tone = toDb(toneHard, hard.toneFilled, hard.toneEnd, tonePeak);
    r->noise = toDb(hard.noise, hard.noiseFilled, hard.noiseEnd, noisePeak);
    if (toneSoft)
        r->toneSoft = toDb(smoothCrests(soft.tone, soft.toneFilled), soft.toneFilled, soft.toneEnd, tonePeak);
    if (noiseSoft)
        r->noiseSoft = toDb(soft.noise, soft.noiseFilled, soft.noiseEnd, noisePeak);
    return r;
}

void HitAnalyser::run()
{
    while (!threadShouldExit())
    {
        int ch = -1;
        syd::ChannelParams sound;
        {
            const juce::ScopedLock sl(lock_);
            if (pendingCh_ >= 0)
            {
                ch = pendingCh_;
                sound = pendingSound_;
                pendingCh_ = -1;
                busy_ = true;
            }
        }
        if (ch < 0)
        {
            wait(-1);
            continue;
        }
        auto r = analyse(sound, [this] { return threadShouldExit(); });
        {
            const juce::ScopedLock sl(lock_);
            if (r != nullptr)
                results_[size_t(ch)] = r;
            busy_ = false;
        }
        ++generation_;
    }
}

//==============================================================================
LevelView::LevelView(Context& ctx, int ch, bool noise) : ctx_(ctx), ch_(ch), noise_(noise) { setInterceptsMouseClicks(false, false); }

void LevelView::refresh()
{
    if (ctx_.analyser == nullptr)
        return;
    auto r = ctx_.analyser->get(ch_, HitAnalyser::levelSound(ctx_, ch_));
    const int decay = ctx_.value(ch_, int(noise_ ? P::NoiseDecay : P::ToneDecay));
    // Mix 0 silences the tone and Mix 40 the noise (effects-and-output.md 1): that part is drawn
    // greyed out, as an unused control is
    const int mix = ctx_.value(ch_, int(P::Mix));
    const bool silent = noise_ ? mix >= 40 : mix <= 0;
    if (r != shown_ || decay != shownDecay_ || silent != shownSilent_)
    {
        shown_ = r;
        shownDecay_ = decay;
        shownSilent_ = silent;
        repaint();
    }
}

void LevelView::paint(juce::Graphics& g)
{
    const auto& t = theme::current();
    const bool soft = shown_ != nullptr && !(noise_ ? shown_->noiseSoft : shown_->toneSoft).empty();
    const auto f = drawFrame(g, getLocalBounds().toFloat(),
                             juce::String(noise_ ? "NOISE LEVEL" : "TONE LEVEL") + (soft ? "   THIN LINE: SOFT HIT" : ""));

    // time grid: 10 ms, 100 ms, 1 s, 10 s
    static const std::pair<double, const char*> ticks[] = { { 0.01, "10 MS" }, { 0.1, "100 MS" }, { 1.0, "1 S" }, { 10.0, "10 S" } };
    for (const auto& [s, text] : ticks)
    {
        const float x = std::round(timeX(f.plot, s));
        g.setColour(gridColour());
        g.fillRect(x, f.plot.getY(), 1.0f, f.plot.getHeight());
        g.setColour(t.secondary);
        axisLabel(g, f, x, text);
    }
    levelGrid(g, f);
    if (shown_ == nullptr)
        return;

    const auto& main = noise_ ? shown_->noise : shown_->tone;
    const float alpha = shownSilent_ ? 0.35f : 1.0f;
    if (soft)
    {
        g.setColour(t.ink.withAlpha(0.6f * alpha));
        g.strokePath(levelPath(f.plot, noise_ ? shown_->noiseSoft : shown_->toneSoft, !noise_),
                     juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour(t.ink.withAlpha(alpha));
    g.strokePath(levelPath(f.plot, main, !noise_), juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // the decay time as the knob shows it, marked where the hard hit is at that time
    const double decay = syd::host::noiseDecaySeconds(shownDecay_);
    const float db = levelAt(main, decay);
    const juce::Point<float> at { timeX(f.plot, decay), levelY(f.plot, std::isfinite(db) ? db : kFloorDb) };
    drawMark(g, f.plot, at, juce::String(syd::host::formatTime(decay)).toUpperCase(),
             [&](float x) { return levelYAt(f.plot, main, x); }, alpha);
}

//==============================================================================
double filterResponseDb(int type, int freq, int res, double hz)
{
    // noise.md 4 and 5: the bilinear state-variable section, the FIR in front of it and the
    // input gain G of each type, with the Mix gain n left out (it scales every type alike)
    type = juce::jlimit(0, 6, type);
    res = juce::jlimit(0, 20, res);
    const double fc = juce::jmin(syd::host::filterCutoffHz(freq, type), kFs * 0.49);
    const double g20 = res == 0 ? 32767.0 : 1638.0 * (20 - res);
    const double R = (g20 * 29184.0 / 32768.0 + 3584.0) / 32768.0;
    static const double lo[] = { 1812, 2560, 21539, 21539, 7215, 10240, 2560 };
    static const double hi[] = { 5600, 6656, 13312, 13312, 21048, 26624, 6656 };
    static const double scale[] = { 32767, 32113, 32767, 32767, 32113, 31457, 32767 };
    static const double offset[] = { 0, 655, 0, 0, 0, 0, 0 };
    const double qsq = (32767.0 - g20) * (32767.0 - g20) / 32768.0;
    const double qw = (lo[type] + (32767.0 - qsq) * (hi[type] - lo[type]) / 32768.0) / 32768.0;
    const double base = freq >= 50 ? 32767.0 : 655.0 * juce::jmax(0, freq);
    const double c = juce::jlimit(0.0, 32767.0, base * scale[type] / 32768.0 + offset[type]) / 32768.0;
    const double gw = std::tan(juce::MathConstants<double>::pi * fc / kFs);
    const double d2 = 1.0 + 2.0 * R * gw + gw * gw;

    using C = std::complex<double>;
    const double w = 2.0 * juce::MathConstants<double>::pi * hz / kFs;
    const C z1 = std::polar(1.0, -w), z2 = z1 * z1;
    const C A = (1.0 + 2.0 * R * gw + gw * gw) + (2.0 * gw * gw - 2.0) * z1 + (1.0 - 2.0 * R * gw + gw * gw) * z2;
    double m = 0;
    if (type <= 1)
        m = 4.0 * qw * std::abs(gw * gw * (1.0 + z1) * (1.0 + z1) / A);
    else if (type <= 3)
        m = 4.0 * R * qw * std::abs(gw * (1.0 - z2) / A);
    else if (type <= 5)
        m = d2 * qw * (1.0 - 0.9766 * (c / 4.0 + c * c / 4.0 + c * c * c / 2.0)) * std::abs((1.0 - z1) * (1.0 - z1) / A);
    else
        m = d2 * qw * (1.0 - c * (R - R * R)) * std::abs((1.0 + z1) * (1.0 + z1) * (1.0 - z1) * (1.0 - z1) / A);
    if (type == 1 || type == 3 || type >= 5)
        m *= m;
    constexpr double ref = 4.0 * 5600.0 / 32768.0; // LP12 at Res 0, pass band
    return 20.0 * std::log10(juce::jmax(1e-9, m / ref));
}

FilterCurveView::FilterCurveView(Context& ctx, int ch) : ctx_(ctx), ch_(ch) { setInterceptsMouseClicks(false, false); }

void FilterCurveView::refresh()
{
    const std::array<int, 3> now { ctx_.value(ch_, int(P::NoiseFilterType)), ctx_.value(ch_, int(P::NoiseFilterFreq)),
                                   ctx_.value(ch_, int(P::NoiseFilterRes)) };
    if (now != shown_)
    {
        shown_ = now;
        repaint();
    }
}

void FilterCurveView::paint(juce::Graphics& g)
{
    const auto& t = theme::current();
    const int type = ctx_.value(ch_, int(P::NoiseFilterType));
    const int freq = ctx_.value(ch_, int(P::NoiseFilterFreq));
    const int res = ctx_.value(ch_, int(P::NoiseFilterRes));
    static const char* const names[] = { "LP12", "LP24", "BP6", "BP12", "HP12", "HP24", "HPHC" };
    const auto f = drawFrame(g, getLocalBounds().toFloat(), "FILTER " + kDot + " " + names[juce::jlimit(0, 6, type)]);

    constexpr double fLo = 20.0, fHi = 20000.0, dbTop = 18.0, dbBottom = -42.0;
    auto xOf = [&](double hz) { return f.plot.getX() + f.plot.getWidth() * float(std::log(hz / fLo) / std::log(fHi / fLo)); };
    auto yOf = [&](double db) { return f.plot.getY() + f.plot.getHeight() * float((dbTop - juce::jlimit(dbBottom, dbTop, db)) / (dbTop - dbBottom)); };
    static const std::pair<double, const char*> ticks[] = { { 100.0, "100" }, { 1000.0, "1K" }, { 10000.0, "10K" } };
    for (const auto& [hz, text] : ticks)
    {
        const float x = std::round(xOf(hz));
        g.setColour(gridColour());
        g.fillRect(x, f.plot.getY(), 1.0f, f.plot.getHeight());
        g.setColour(t.secondary);
        axisLabel(g, f, x, text);
    }
    g.setColour(t.track); // 0 dB: LP12's pass band at Res 0
    g.fillRect(f.plot.getX(), std::round(yOf(0.0)), f.plot.getWidth(), 1.0f);
    g.setColour(gridColour());
    g.fillRect(f.plot.getX(), std::round(yOf(-24.0)), f.plot.getWidth(), 1.0f);

    // up to the engine's Nyquist frequency, 19 kHz
    juce::Path p;
    const int n = 200;
    const double top = kFs * 0.4995;
    for (int i = 0; i <= n; ++i)
    {
        const double hz = fLo * std::pow(top / fLo, double(i) / n);
        const juce::Point<float> pt { xOf(hz), yOf(filterResponseDb(type, freq, res, hz)) };
        if (i == 0)
            p.startNewSubPath(pt);
        else
            p.lineTo(pt);
    }
    g.setColour(t.ink);
    g.strokePath(p, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // the cutoff, as the FREQ knob shows it
    const double fc = juce::jmin(syd::host::filterCutoffHz(freq, type), top);
    auto curveY = [&](float x)
    {
        const double hz = fLo * std::pow(fHi / fLo, double((x - f.plot.getX()) / f.plot.getWidth()));
        return hz > top ? f.plot.getBottom() : yOf(filterResponseDb(type, freq, res, hz));
    };
    drawMark(g, f.plot, { xOf(fc), yOf(filterResponseDb(type, freq, res, fc)) }, juce::String(syd::host::formatHz(fc)).toUpperCase(), curveY);
}
} // namespace ui
