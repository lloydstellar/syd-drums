#include "Drawings.h"

#include "ParamSpec.h"

#include <cmath>
#include <complex>

namespace ui
{
namespace
{
using P = syd::Param;
constexpr double kFs = 38085.9375, kF2 = kFs / 2.0;

double tau(int d) { return syd::host::noiseDecaySeconds(juce::jlimit(0, 50, d)); }

// T60 of the tone body, type EXP, at full velocity (tone-common.md 5.3)
double toneT60(int d)
{
    static const double pts[][2] = { { 0, 0.0076 }, { 10, 0.12 }, { 20, 0.47 }, { 25, 0.85 }, { 30, 1.49 },
                                     { 35, 2.64 }, { 40, 4.75 }, { 45, 7.9 }, { 47, 11.9 }, { 50, 11.9 } };
    d = juce::jlimit(0, 50, d);
    for (size_t i = 1; i < std::size(pts); ++i)
        if (d <= pts[i][0])
        {
            const double f = (d - pts[i - 1][0]) / (pts[i][0] - pts[i - 1][0]);
            return std::exp(std::log(pts[i - 1][1]) + f * (std::log(pts[i][1]) - std::log(pts[i - 1][1])));
        }
    return 11.9;
}

// weight of Decay against Dec Lo for a hit of velocity v (0..1), envelopes.md 3
double weightDecay(double v, bool decLoOn)
{
    if (!decLoOn)
        return 1.0;
    const double t = juce::jmax(0.0, v - 0.25) * 4.0 / 3.0;
    return juce::jmin(1.0, t * t);
}

float chooseRange(float duration)
{
    static const float ranges[] = { 0.05f, 0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 20.0f };
    for (float r : ranges)
        if (duration <= r * 1.02f)
            return r;
    return 20.0f;
}
} // namespace

juce::String timeRangeText(float s)
{
    return s < 1.0f ? "0 TO " + juce::String(juce::roundToInt(s * 1000.0f)) + " MS" : "0 TO " + juce::String(juce::roundToInt(s)) + " S";
}

Drawing::Drawing(Context& ctx, int ch, std::vector<int> targets) : ctx_(ctx), ch_(ch), targets_(std::move(targets))
{
    setInterceptsMouseClicks(false, false);
}

void Drawing::refresh()
{
    std::vector<int> now;
    for (int t : targets_)
        now.push_back(v(t));
    if (now != shown_)
    {
        shown_ = std::move(now);
        repaint();
    }
}

void Drawing::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colour::hairline);
    g.fillRect(r.removeFromTop(1.0f));
    float duration = 0.1f;
    const auto cs = curves(duration);
    const float range = chooseRange(duration);
    g.setColour(colour::pale);
    drawText(g, caption(range), r.withHeight(20.0f).withTrimmedTop(5.0f), label(12.0f), juce::Justification::topRight);
    const auto plot = r.withTrimmedTop(8.0f).withTrimmedBottom(2.0f);
    for (const auto& c : cs)
    {
        if (c.points.empty())
            continue;
        juce::Path p;
        bool first = true;
        for (const auto& pt : c.points)
        {
            const float x = plot.getX() + plot.getWidth() * juce::jmin(1.0f, pt.x / range);
            const float y = plot.getBottom() - plot.getHeight() * juce::jlimit(0.0f, 1.0f, pt.y);
            if (first)
                p.startNewSubPath(x, y);
            else
                p.lineTo(x, y);
            first = false;
            if (pt.x > range)
                break;
        }
        if (c.points.back().x < range)
            p.lineTo(plot.getRight(), plot.getBottom() - plot.getHeight() * juce::jlimit(0.0f, 1.0f, c.points.back().y));
        g.setColour(colour::white.withAlpha(c.alpha));
        g.strokePath(p, juce::PathStrokeType(c.alpha < 1.0f ? 1.5f : 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

//==============================================================================
ToneEnvelopeView::ToneEnvelopeView(Context& ctx, int ch)
    : Drawing(ctx, ch, { int(P::ToneDecay), int(P::ToneDecayType), int(P::ToneDecLo), int(P::TonePunch), int(P::ToneWave) })
{
}

juce::String ToneEnvelopeView::caption(float range) const
{
    return "TONE LEVEL " + kDot + " " + timeRangeText(range) + (v(int(P::ToneDecLo)) > 0 ? "   THIN LINE: SOFT HIT" : "");
}

std::vector<Drawing::Curve> ToneEnvelopeView::curves(float& duration) const
{
    const int d = v(int(P::ToneDecay)), type = v(int(P::ToneDecayType)), decLo = v(int(P::ToneDecLo));
    const int punch = v(int(P::TonePunch)), wave = v(int(P::ToneWave));
    const bool cymbal = wave == 35 || wave == 36; // C1 and C2 have no punch part
    const double pamt = cymbal ? 0.0 : (punch == 1 ? 0.2063 : punch == 2 ? 0.5 : punch == 3 ? 1.0 : 0.0);
    const double tp = 0.002 + 0.198 * (std::pow(2.0, 0.08 * d) - 1.0) / 15.0;
    const int lo = juce::jmax(0, decLo - 1);

    auto make = [&](double vel, float alpha, double& len)
    {
        const double wD = weightDecay(vel, decLo > 0), wL = 1.0 - wD;
        double t60 = 0, rate = 0;
        if (type == 0)
            len = t60 = wD * toneT60(d) + wL * toneT60(lo);
        else
        {
            rate = wD / tau(d) + wL / tau(lo);
            len = 1.0 / rate;
        }
        len = juce::jmax(len, tp);
        Curve c;
        c.alpha = alpha;
        const int n = 240;
        for (int i = 0; i <= n; ++i)
        {
            const double t = len * 1.05 * i / n;
            const double body = type == 0 ? std::pow(10.0, -3.0 * t / t60) : juce::jmax(0.0, 1.0 - t * rate);
            const double pun = pamt * juce::jmax(0.0, 1.0 - t / tp);
            c.points.push_back({ float(t), float(vel * (body + 2.0 * pun * body) / (1.0 + 2.0 * pamt)) });
        }
        return c;
    };
    double len = 0;
    std::vector<Curve> out { make(0.992, 1.0f, len) };
    duration = float(len);
    if (decLo > 0)
    {
        double softLen = 0;
        out.push_back(make(0.32, 0.6f, softLen));
        duration = float(juce::jmax(len, softLen));
    }
    return out;
}

//==============================================================================
NoiseEnvelopeView::NoiseEnvelopeView(Context& ctx, int ch)
    : Drawing(ctx, ch,
              { int(P::NoiseAtkMode), int(P::NoiseAttack), int(P::NoiseDecay), int(P::NoiseDecayType), int(P::NoiseDecLo) })
{
}

juce::String NoiseEnvelopeView::caption(float range) const { return "NOISE LEVEL " + kDot + " " + timeRangeText(range); }

std::vector<Drawing::Curve> NoiseEnvelopeView::curves(float& duration) const
{
    const int mode = v(int(P::NoiseAtkMode)), a = v(int(P::NoiseAttack)), d = v(int(P::NoiseDecay));
    const int type = v(int(P::NoiseDecayType)), decLo = v(int(P::NoiseDecLo));
    const int lo = juce::jmax(0, decLo - 1);
    const double wD = weightDecay(0.992, decLo > 0), wL = 1.0 - wD;
    const double td = wD * tau(d) + wL * tau(lo); // crossfaded decay length
    Curve c;
    auto& pts = c.points;

    if (mode == 0)
    {
        const double ta = syd::host::noiseAttackSeconds(a);
        pts.push_back({ 0.0f, 0.0f });
        pts.push_back({ float(ta), 1.0f });
        double len = 0;
        if (type == 0)
        {
            const double t36 = 1.015 * td;
            len = t36 * 1.7;
            for (int i = 1; i <= 200; ++i)
            {
                const double t = len * i / 200.0;
                pts.push_back({ float(ta + t), float(std::pow(10.0, -1.8 * t / t36)) });
            }
        }
        else if (type == 1)
        {
            len = 1.0 / (wD / tau(d) + wL / tau(lo));
            pts.push_back({ float(ta + len), 0.0f });
        }
        else
        {
            const double hold = td;
            pts.push_back({ float(ta + hold), 1.0f });
            for (int i = 1; i <= 20; ++i)
            {
                const double t = 0.006 * i / 20.0;
                pts.push_back({ float(ta + hold + t), float(std::exp(-t / 0.00081)) });
            }
            len = hold + 0.006;
        }
        duration = float(ta + len);
        return { c };
    }

    // LFO1..3 and CLP1..9 (envelopes.md 8)
    const double period = 1.0 / syd::host::lfoRateHz(a);
    const bool clap = mode >= 4;
    const double fast = 4.0 / kF2;
    double rise = fast, fall = period;
    if (mode == 2)
    {
        rise = period;
        fall = 32.0 / kF2;
    }
    else if (mode == 3)
        rise = fall = period * 0.5;
    const double cyclesInDecay = juce::jmax(0.01, td / period);
    std::vector<double> peaks;
    if (type == 2)
        peaks.assign(size_t(juce::jmin(2000.0, std::floor(cyclesInDecay) + 1.0)), 1.0);
    else if (type == 1)
    {
        const double step = (clap ? 0.5 : 1.0) / cyclesInDecay;
        const int count = clap ? int(std::floor(cyclesInDecay)) + 1 : int(std::ceil(1.0 / step));
        for (int k = 0; k < juce::jmin(2000, count); ++k)
            peaks.push_back(juce::jmax(0.0, 1.0 - k * step));
    }
    else
    {
        const double n = clap ? 3.0 * cyclesInDecay : cyclesInDecay;
        const double factor = std::pow(10.0, -1.8 / n);
        const int count = clap ? int(std::floor(cyclesInDecay)) + 1 : int(std::ceil(std::log(0.001) / std::log(factor)));
        double p = 1.0;
        for (int k = 0; k < juce::jlimit(1, 2000, count); ++k, p *= factor)
            peaks.push_back(p);
    }
    double t = 0;
    pts.push_back({ 0.0f, 0.0f });
    for (size_t k = 0; k < peaks.size(); ++k)
    {
        pts.push_back({ float(t + rise), float(peaks[k]) });
        const bool last = k + 1 == peaks.size();
        if (clap && last)
        {
            static const double tails[] = { 17.4, 28.9, 42.5, 58.3, 78.2, 101, 132, 172, 215 };
            const double tc = tails[juce::jlimit(0, 8, mode - 4)] / 1000.0;
            for (int i = 1; i <= 60; ++i)
            {
                const double x = 5.0 * tc * i / 60.0;
                pts.push_back({ float(t + rise + x), float(peaks[k] * std::exp(-x / tc)) });
            }
            t += rise + 5.0 * tc;
        }
        else
        {
            t += rise + fall;
            pts.push_back({ float(t), 0.0f });
        }
    }
    duration = float(t);
    return { c };
}

//==============================================================================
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
    const int type = ctx_.value(ch_, int(P::NoiseFilterType));
    const int freq = ctx_.value(ch_, int(P::NoiseFilterFreq));
    const int res = ctx_.value(ch_, int(P::NoiseFilterRes));
    const double fc = juce::jmin(syd::host::filterCutoffHz(freq, type), kFs * 0.49);
    const double R = 1.0 / (2.0 * syd::host::filterQ(res));
    const double gw = std::tan(juce::MathConstants<double>::pi * fc / kFs);

    auto r = getLocalBounds().toFloat();
    g.setColour(colour::hairline);
    g.fillRect(r.removeFromTop(1.0f));
    static const char* const names[] = { "LP12", "LP24", "BP6", "BP12", "HP12", "HP24", "HPHC" };
    g.setColour(colour::pale);
    drawText(g, "FILTER " + kDot + " " + names[juce::jlimit(0, 6, type)], r.withHeight(20.0f).withTrimmedTop(5.0f), label(12.0f),
             juce::Justification::topRight);
    const auto plot = r.withTrimmedTop(8.0f).withTrimmedBottom(2.0f);

    using C = std::complex<double>;
    auto response = [&](double f)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * f / kFs;
        const C z1 = std::polar(1.0, -w), z2 = z1 * z1;
        const C A = (1.0 + 2.0 * R * gw + gw * gw) + (2.0 * gw * gw - 2.0) * z1 + (1.0 - 2.0 * R * gw + gw * gw) * z2;
        C h;
        if (type <= 1)
            h = gw * gw * (1.0 + z1) * (1.0 + z1) / A;
        else if (type <= 3)
            h = 2.0 * R * gw * (1.0 - z2) / A;
        else
            h = (1.0 - z1) * (1.0 - z1) / A;
        double m = std::abs(h);
        if (type == 1 || type == 3 || type >= 5)
            m *= m;
        if (type == 6)
            m *= std::pow(std::abs((1.0 + z1) * 0.5), 4.0);
        return 20.0 * std::log10(juce::jmax(1e-9, m));
    };
    constexpr double fLo = 20.0, fHi = 18000.0, dbTop = 18.0, dbBottom = -42.0;
    juce::Path p;
    const int n = 200;
    for (int i = 0; i <= n; ++i)
    {
        const double f = fLo * std::pow(fHi / fLo, double(i) / n);
        const double db = juce::jlimit(dbBottom, dbTop, response(f));
        const float x = plot.getX() + plot.getWidth() * float(i) / float(n);
        const float y = plot.getY() + plot.getHeight() * float((dbTop - db) / (dbTop - dbBottom));
        if (i == 0)
            p.startNewSubPath(x, y);
        else
            p.lineTo(x, y);
    }
    // 0 dB line
    const float y0 = plot.getY() + plot.getHeight() * float(dbTop / (dbTop - dbBottom));
    g.setColour(colour::track);
    g.fillRect(juce::Rectangle<float>(plot.getX(), y0, plot.getWidth(), 1.0f));
    g.setColour(colour::white);
    g.strokePath(p, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace ui
