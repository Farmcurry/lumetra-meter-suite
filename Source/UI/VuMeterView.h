#pragma once
/*
    VuMeterView.h
    -------------
    Skeuomorphic analog VU meter (one channel). The needle position comes from
    the engine's 2nd-order VU ballistics (300 ms, ~1.3 % overshoot); this view
    only maps it onto the classic VU scale, whose deflection is linear in
    voltage: -20 VU sits near the left stop, 0 VU at ~71 %, +3 VU at full scale.

    0 VU = Reference dBFS (default -18) = Line-Up dBu (default +4).
    Clip LED lights for 1.5 s when the channel reaches 0 dBFS.

    VuPairView puts L and R side by side.
*/
#include "ViewContext.h"

namespace lumetra::ui
{
class VuMeterView : public juce::Component
{
public:
    VuMeterView (ViewContext& c, int channel) : ctx (c), channelIndex (channel) {}
    void tick();
    void paint (juce::Graphics&) override;

private:
    float vuToPosition (float vu) const noexcept;

    ViewContext& ctx;
    int channelIndex;
    uint32_t lastClipCount = 0;
    double clipUntilMs = 0.0;
};

class VuPairView : public MeterView
{
public:
    explicit VuPairView (ViewContext& c) : MeterView (c), left (c, 0), right (c, 1)
    {
        addAndMakeVisible (left);
        addAndMakeVisible (right);
    }
    void tick() override { left.tick(); right.tick(); }
    void resized() override
    {
        auto r = getLocalBounds();
        const int gap = ui().ipx (8.0f);
        left.setBounds (r.removeFromLeft ((r.getWidth() - gap) / 2));
        right.setBounds (r.withTrimmedLeft (gap));
    }

private:
    VuMeterView left, right;
};
} // namespace lumetra::ui
