#pragma once
/*
    LoudnessHistoryView.h
    ---------------------
    Scrolling loudness graph:
      * short-term loudness as a pale-blue filled area, momentary as a
        yellow-green line (red above target + tolerance);
      * target line and tolerance band;
      * spans 10 s / 30 s / 1 / 5 / 10 min, Relative (-18..+9 LU) or Absolute scale;
      * Auto Scroll: follows "now". Drag / mouse-wheel to scroll back (turns
        Auto Scroll off); double-click to jump back to live;
      * overview strip under the graph showing the whole stored history
        (up to 60 min) with the visible window; click it to jump.

    Data comes from the engine's LoudnessHistory (10 points / s).
*/
#include "ViewContext.h"

namespace lumetra::ui
{
class LoudnessHistoryView : public MeterView
{
public:
    explicit LoudnessHistoryView (ViewContext& c) : MeterView (c) {}

    void tick() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    int spanPoints() const;
    void setViewEnd (double newEnd);
    void disableAutoScroll();
    float valueToY (float lufs, juce::Rectangle<float> area) const;

    juce::Rectangle<float> graphArea, overviewArea, axisArea;
    double viewEnd = 0.0;          // history index at the right edge (when not auto-scrolling)
    double dragStartViewEnd = 0.0;
    uint32_t lastGeneration = 0;
    float scaleTop = 9.0f, scaleBottom = -18.0f; // in display units (LU or LUFS)
    bool relative = true;
    float target = -23.0f;
};
} // namespace lumetra::ui
