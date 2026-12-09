#include "MainLayout.h"

namespace lumetra::ui
{
namespace
{
    const std::vector<double> defaultRows  { 0.64, 0.36 };
    const std::vector<double> defaultTop   { 0.20, 0.80 };
    const std::vector<double> defaultStack { 0.46, 0.54 };
    const std::vector<double> defaultRow1  { 0.64, 0.36 };
    const std::vector<double> defaultRow2  { 0.62, 0.38 }; // goniometer | VU (VU kept compact)
    const std::vector<double> defaultRow3  { 0.38, 0.32, 0.30 };
    constexpr float collapsedStrip = 42.0f; // reference px
} // namespace

MainLayout::MainLayout (ViewContext& c)
    : ctx (c),
      history (c), tiles (c), bars (c), gonio (c), vu (c), spectrum (c), spectrogram (c), stereoHistory (c),
      stSpan (c.apvts, ids::stHistSpan), stRange (c.apvts, ids::stBalRange),
      histSpan (c.apvts, ids::histSpan), histScale (c.apvts, ids::histScale), target (c.apvts, ids::target),
      gating (c.apvts, ids::gatingMode), meterScale (c.apvts, ids::meterScale), rtaAvg (c.apvts, ids::rtaAvg),
      fftSize (c.apvts, ids::fftSize), fftWindow (c.apvts, ids::fftWindow), fftSlope (c.apvts, ids::fftSlope),
      fftChannel (c.apvts, ids::fftChannel), sgColormap (c.apvts, ids::sgColormap), sgDirection (c.apvts, ids::sgDirection),
      dawSync (c.apvts, ids::dawSync, "DAW Sync"), autoScroll (c.apvts, ids::autoScroll, "Auto Scroll"),
      tpMode (c.apvts, ids::tpMode, "TP"), agc (c.apvts, ids::gonioAutoGain, "AGC"),
      fftShow (c.apvts, ids::fftShow, "FFT"), fftPeak (c.apvts, ids::fftPeak, "Peak"),
      historyPanel (c.ui, "history", "Loudness History", history),
      tilesPanel (c.ui, "tiles", "Loudness", tiles),
      barsPanel (c.ui, "bars", "Peak/RMS", bars),
      gonioPanel (c.ui, "gonio", "Goniometer", gonio),
      vuPanel (c.ui, "vu", "VU", vu),
      spectrumPanel (c.ui, "rta", "RTA / FFT", spectrum),
      spectrogramPanel (c.ui, "spectrogram", "Spectrogram", spectrogram),
      stereoHistoryPanel (c.ui, "stereohistory", "Stereo History", stereoHistory),
      row1 (c.ui, SplitContainer::Orientation::horizontal),
      row2 (c.ui, SplitContainer::Orientation::horizontal),
      stack (c.ui, SplitContainer::Orientation::vertical),
      top (c.ui, SplitContainer::Orientation::horizontal),
      row3 (c.ui, SplitContainer::Orientation::horizontal),
      rows (c.ui, SplitContainer::Orientation::vertical)
{
    // ---- header controls ---------------------------------------------------------
    historyPanel.addHeaderControl (histSpan, 100);
    historyPanel.addHeaderControl (histScale, 122);
    historyPanel.addHeaderControl (dawSync, 112);
    historyPanel.addHeaderControl (autoScroll, 124);
    tilesPanel.addHeaderControl (target, 230);
    tilesPanel.addHeaderControl (gating, 120);
    barsPanel.addHeaderControl (meterScale, 136);
    barsPanel.addHeaderControl (tpMode, 52);
    gonioPanel.addHeaderControl (agc, 64);
    spectrumPanel.addHeaderControl (rtaAvg, 120);
    spectrumPanel.addHeaderControl (fftShow, 62);
    spectrumPanel.addHeaderControl (fftSize, 98);
    spectrumPanel.addHeaderControl (fftWindow, 150);
    spectrumPanel.addHeaderControl (fftSlope, 108);
    spectrumPanel.addHeaderControl (fftPeak, 70);
    spectrumPanel.addHeaderControl (fftChannel, 98);
    spectrumPanel.addHeaderControl (stackButton, 31);
    spectrogramPanel.addHeaderControl (sgColormap, 120);
    spectrogramPanel.addHeaderControl (sgDirection, 136);
    spectrogramPanel.setContentIsGLHole (true);
    stereoHistoryPanel.addHeaderControl (stRange, 112);
    stereoHistoryPanel.addHeaderControl (stSpan, 92);

    stackButton.onClick = [this] { ctx.setParam (ids::stacked, ctx.paramBool (ids::stacked) ? 0.0f : 1.0f); };

    for (auto* p : allPanels())
        p->onCollapsedChanged = [this] (Panel&) { storeCollapsed(); resized(); };

    // ---- splitters --------------------------------------------------------------
    auto panelItem = [] (Panel& p, double prop, float minSize = 140.0f)
    {
        SplitContainer::Item it;
        it.component = &p;
        it.proportion = prop;
        it.isCollapsed = [&p] { return p.isCollapsed(); };
        it.collapsedSize = [] { return collapsedStrip; };
        it.minSize = minSize;
        return it;
    };
    auto rowItem = [] (SplitContainer& row, std::vector<Panel*> panels, double prop)
    {
        SplitContainer::Item it;
        it.component = &row;
        it.proportion = prop;
        it.isCollapsed = [panels] { for (auto* p : panels) if (! p->isCollapsed()) return false; return true; };
        it.collapsedSize = [] { return collapsedStrip; };
        it.minSize = 120.0f;
        return it;
    };

    row1.setItems ({ panelItem (historyPanel, 0.64, 300), panelItem (tilesPanel, 0.36, 300) });
    row2.setItems ({ panelItem (gonioPanel, 0.62, 260), panelItem (vuPanel, 0.38, 260) });
    stack.setItems ({ rowItem (row1, { &historyPanel, &tilesPanel }, 0.5),
                      rowItem (row2, { &gonioPanel, &vuPanel }, 0.5) });
    top.setItems ({ panelItem (barsPanel, 0.2, 200),
                    rowItem (stack, { &historyPanel, &tilesPanel, &gonioPanel, &vuPanel }, 0.8) });
    row3.setItems ({ panelItem (spectrumPanel, 0.38, 300), panelItem (spectrogramPanel, 0.32, 260), panelItem (stereoHistoryPanel, 0.30, 260) });
    rows.setItems ({ rowItem (top, { &barsPanel, &historyPanel, &tilesPanel, &gonioPanel, &vuPanel }, 0.62),
                     rowItem (row3, { &spectrumPanel, &spectrogramPanel, &stereoHistoryPanel }, 0.38) });
    addAndMakeVisible (rows);

    row1.onProportionsChanged  = [this] { storeProportions (layoutIds::row1, row1); };
    row2.onProportionsChanged  = [this] { storeProportions (layoutIds::row2, row2); };
    stack.onProportionsChanged = [this] { storeProportions (layoutIds::stack, stack); };
    top.onProportionsChanged   = [this] { storeProportions (layoutIds::top, top); };
    row3.onProportionsChanged = [this] { storeProportions (layoutIds::row3, row3); };
    rows.onProportionsChanged = [this] { storeProportions (layoutIds::rows, rows); };

    reloadFromState();
}

std::vector<Panel*> MainLayout::allPanels()
{
    return { &historyPanel, &tilesPanel, &barsPanel, &gonioPanel, &vuPanel, &spectrumPanel, &spectrogramPanel, &stereoHistoryPanel };
}

void MainLayout::reloadFromState()
{
    auto layout = ctx.state.getLayout();
    // (Strings with the wrong number of entries - e.g. from the v1.0 layout - fall back to defaults.)
    rows.setProportions  (SplitContainer::proportionsFromString (layout[layoutIds::rows].toString(), 2, defaultRows));
    top.setProportions   (SplitContainer::proportionsFromString (layout[layoutIds::top].toString(), 2, defaultTop));
    stack.setProportions (SplitContainer::proportionsFromString (layout[layoutIds::stack].toString(), 2, defaultStack));
    row1.setProportions  (SplitContainer::proportionsFromString (layout[layoutIds::row1].toString(), 2, defaultRow1));
    row2.setProportions  (SplitContainer::proportionsFromString (layout[layoutIds::row2].toString(), 2, defaultRow2));
    row3.setProportions (SplitContainer::proportionsFromString (layout[layoutIds::row3].toString(), 3, defaultRow3));

    juce::StringArray collapsed;
    collapsed.addTokens (layout[layoutIds::collapsed].toString(), ",", {});
    for (auto* p : allPanels())
        p->setCollapsed (collapsed.contains (p->getId()), false);

    updateStackOrientation();
    resized();
}

void MainLayout::resetLayout()
{
    ctx.state.beginTransaction ("Reset layout");
    auto layout = ctx.state.getLayout();
    auto* um = &ctx.state.getUndoManager();
    for (auto id : { layoutIds::rows, layoutIds::top, layoutIds::stack, layoutIds::row1, layoutIds::row2, layoutIds::row3, layoutIds::collapsed })
        layout.removeProperty (id, um);
    ctx.setParam (ids::stacked, 0.0f);
    reloadFromState();
}

void MainLayout::storeProportions (const juce::Identifier& id, SplitContainer& s)
{
    ctx.state.beginTransaction ("Resize panels");
    ctx.state.getLayout().setProperty (id, SplitContainer::proportionsToString (s.getProportions()), &ctx.state.getUndoManager());
}

void MainLayout::storeCollapsed()
{
    juce::StringArray ids;
    for (auto* p : allPanels())
        if (p->isCollapsed()) ids.add (p->getId());
    ctx.state.beginTransaction ("Collapse panel");
    ctx.state.getLayout().setProperty (layoutIds::collapsed, ids.joinIntoString (","), &ctx.state.getUndoManager());
}

void MainLayout::updateStackOrientation()
{
    const bool stacked = ctx.paramBool (ids::stacked);
    lastStacked = stacked;
    stackButton.setToggleState (stacked, juce::dontSendNotification);
    row3.setOrientation (stacked ? SplitContainer::Orientation::vertical : SplitContainer::Orientation::horizontal);
}

void MainLayout::refreshScale()
{
    // Header heights and fonts depend on the scale: relayout everything.
    for (auto* p : allPanels())
        p->resized();
    resized();
    vu.resized();
}

void MainLayout::tick()
{
    if (ctx.paramBool (ids::stacked) != lastStacked)
        updateStackOrientation();

    history.tick();
    tiles.tick();
    bars.tick();
    gonio.tick();
    vu.tick();
    spectrum.tick();
    spectrogram.tick();
    stereoHistory.tick();
}

void MainLayout::resized()
{
    rows.setBounds (getLocalBounds());
    rows.resized();
    top.resized();
    stack.resized();
    row1.resized();
    row2.resized();
    row3.resized();
}
} // namespace lumetra::ui
