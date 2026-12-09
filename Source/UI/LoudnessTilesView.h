#pragma once
/*
    LoudnessTilesView.h
    -------------------
    3 x 3 grid of loudness read-outs, sized for couch distance:

        MOMENTARY     SHORT-TERM     INTEGRATED
        M MAX         S MAX          TRUE PEAK MAX
        LRA           PLR            PSR

    Each tile shows a large value and a unit label. M/S/I and their maxima turn
    red when above target + tolerance; True Peak turns red above the TP limit.
    In "Relative" history scale the loudness tiles read in LU relative to target.
*/
#include "ViewContext.h"

namespace lumetra::ui
{
class LoudnessTilesView : public MeterView
{
public:
    explicit LoudnessTilesView (ViewContext& c) : MeterView (c) {}
    void paint (juce::Graphics&) override;

private:
    struct Tile
    {
        juce::String label, value, unit, footer;
        bool over = false, onTarget = false, primary = false;
    };
    void drawTile (juce::Graphics&, juce::Rectangle<float>, const Tile&);
};
} // namespace lumetra::ui
