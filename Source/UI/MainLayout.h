#pragma once
/*
    MainLayout.h
    ------------
    The 16:9 grid:

      +-----------+---------------------------------+----------------+
      |           | Loudness history                | Loudness tiles |
      | Peak/RMS  +-------------------+-------------+----------------+
      |  (tall)   | Goniometer        | VU L / R                     |
      +-----------+-------------------+------------------------------+
      | RTA + FFT line        | Spectrogram       | Stereo history   |
      +-----------------------+-------------------+------------------+
      (RTA and spectrogram can also be stacked vertically.)

    The Peak/RMS bars get their own full-height column of the top area, since
    they are the most important real-time meter.

    Every panel collapses, every divider drags. Proportions and collapsed
    panels are stored in the LAYOUT ValueTree (undoable, saved with presets).
*/
#include "Panel.h"
#include "SplitContainer.h"
#include "LoudnessHistoryView.h"
#include "LoudnessTilesView.h"
#include "PeakRmsView.h"
#include "GoniometerView.h"
#include "VuMeterView.h"
#include "SpectrumView.h"
#include "SpectrogramView.h"
#include "StereoHistoryView.h"

namespace lumetra::ui
{
class MainLayout : public juce::Component
{
public:
    explicit MainLayout (ViewContext&);

    void tick();
    void resized() override;

    /** Re-reads proportions / collapsed flags (after undo, preset load, state restore). */
    void reloadFromState();
    void resetLayout();
    void refreshScale();

    SpectrogramView& getSpectrogram() noexcept { return spectrogram; }

private:
    void storeProportions (const juce::Identifier&, SplitContainer&);
    void storeCollapsed();
    void updateStackOrientation();
    std::vector<Panel*> allPanels();

    ViewContext& ctx;

    // Views
    LoudnessHistoryView history;
    LoudnessTilesView tiles;
    PeakRmsView bars;
    GoniometerView gonio;
    VuPairView vu;
    SpectrumView spectrum;
    SpectrogramView spectrogram;
    StereoHistoryView stereoHistory;

    // Header controls
    ParamCombo stSpan, stRange, histSpan, histScale, target, gating, meterScale, rtaAvg, fftSize, fftWindow, fftSlope, fftChannel, sgColormap, sgDirection;
    ParamChip dawSync, autoScroll, tpMode, agc, fftShow, fftPeak;
    IconButton stackButton { "Stack / side by side", Icon::stack, Icon::sideBySide };

    // Panels
    Panel historyPanel, tilesPanel, barsPanel, gonioPanel, vuPanel, spectrumPanel, spectrogramPanel, stereoHistoryPanel;

    // Splitters
    SplitContainer row1, row2, stack, top, row3, rows;
    bool lastStacked = false;
};
} // namespace lumetra::ui
