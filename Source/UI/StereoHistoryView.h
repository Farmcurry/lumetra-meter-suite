#pragma once
/*
    StereoHistoryView.h
    -------------------
    Two scrolling strips over the same time axis:

      POWER BALANCE  one bar per 50 ms slice from a centre line: up = left louder
                     (green), down = right louder (coral). dB scale +-3/6/12.
      CORRELATION    -1..+1 line per slice (green >= 0, red < 0) with a faint band
                     showing the min..max within each pixel column.

    Data: dsp::StereoHistory (20 points / s, 10 minutes). Silent slices are gaps.
    Hover shows time, balance and correlation under the mouse.
*/
#include "ViewContext.h"

namespace lumetra::ui
{
class StereoHistoryView : public MeterView
{
public:
    explicit StereoHistoryView (ViewContext& c) : MeterView (c) {}

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { hover = e.position; }
    void mouseExit (const juce::MouseEvent&) override   { hover = { -1, -1 }; }

private:
    int spanPoints() const;
    float balanceRange() const;

    juce::Rectangle<float> balanceArea, corrArea;
    juce::Point<float> hover { -1, -1 };
};
} // namespace lumetra::ui
