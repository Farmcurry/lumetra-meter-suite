#pragma once
/*
    GoniometerView.h
    ----------------
    Stereo vectorscope (Lissajous, rotated 45 degrees: mono = vertical line,
    out-of-phase = horizontal line) with dot persistence, plus a -1..+1 phase-correlation
    meter and a large L/R balance meter (in dB).

    Points arrive from the analysis thread through a lock-free ItemFifo.
    Persistence is drawn as several "age layers" of vector dots with
    decreasing alpha - no bitmaps, so it stays sharp at any size.
*/
#include "ViewContext.h"

namespace lumetra::ui
{
class GoniometerView : public MeterView
{
public:
    explicit GoniometerView (ViewContext& c);
    void tick() override;
    void paint (juce::Graphics&) override;

private:
    void drawCorrelation (juce::Graphics&, juce::Rectangle<float> area, float correlation);
    void drawBalance (juce::Graphics&, juce::Rectangle<float> area, float balance);

    static constexpr int maxLayers = 90;
    static constexpr int maxPointsPerLayer = 2048;

    struct Layer { std::vector<juce::Point<float>> pts; int count = 0; };
    std::array<Layer, maxLayers> layers;
    int newestLayer = 0;
    float agcEnvelope = 0.05f;
    float gain = 1.0f;
    juce::RectangleList<float> rects;
};
} // namespace lumetra::ui
