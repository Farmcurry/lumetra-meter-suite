#pragma once
/*
    PeakRmsView.h
    -------------
    Vertical bar meters for every input channel (stereo first, up to 12):
      * outer bar = sample peak (or true peak in TP mode), inner bar = RMS;
      * peak-hold line (hold time from settings);
      * Linear (uniform dB) or Non-Linear (IEC 60268-18 style) scale, -60..+3 dB;
      * numeric current + max for Peak and RMS per channel.
*/
#include "ViewContext.h"

namespace lumetra::ui
{
class PeakRmsView : public MeterView
{
public:
    explicit PeakRmsView (ViewContext& c) : MeterView (c) {}
    void tick() override;
    void paint (juce::Graphics&) override;

    /** dB -> 0..1 position for the given scale. Public for reuse/testing. */
    static float dbToPosition (float db, bool nonLinear) noexcept;

private:
    juce::StringArray channelNames;
    int namesForChannels = -1;
    double namesForRate = 0;
};
} // namespace lumetra::ui
