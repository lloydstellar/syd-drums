// Live drawings on the channel page (decision 15): the tone level, the noise envelope and the
// noise filter curve, drawn from the parameters with the spec's timings (tone-common.md 5,
// envelopes.md 2, 7 and 8, noise.md 4 and 5). The shapes are simplified; the times are the
// engine's. They redraw when a parameter they depend on changes.
#pragma once

#include "Controls.h"

#include <vector>

namespace ui
{
class Drawing : public juce::Component
{
public:
    Drawing(Context& ctx, int ch, std::vector<int> targets);
    void refresh();
    void paint(juce::Graphics&) override;

protected:
    // the curve in (seconds, level 0..1) points, and its length in seconds
    struct Curve
    {
        std::vector<juce::Point<float>> points;
        float alpha = 1.0f;
    };
    virtual juce::String caption(float rangeSeconds) const = 0;
    virtual std::vector<Curve> curves(float& duration) const = 0;
    int v(int target) const { return ctx_.value(ch_, target); }

    Context& ctx_;
    const int ch_;

private:
    std::vector<int> targets_, shown_;
};

class ToneEnvelopeView final : public Drawing
{
public:
    ToneEnvelopeView(Context& ctx, int ch);

protected:
    juce::String caption(float range) const override;
    std::vector<Curve> curves(float& duration) const override;
};

class NoiseEnvelopeView final : public Drawing
{
public:
    NoiseEnvelopeView(Context& ctx, int ch);

protected:
    juce::String caption(float range) const override;
    std::vector<Curve> curves(float& duration) const override;
};

class FilterCurveView final : public juce::Component
{
public:
    FilterCurveView(Context& ctx, int ch);
    void refresh();
    void paint(juce::Graphics&) override;

private:
    Context& ctx_;
    const int ch_;
    std::array<int, 3> shown_ { -1, -1, -1 };
};

juce::String timeRangeText(float seconds);
} // namespace ui
