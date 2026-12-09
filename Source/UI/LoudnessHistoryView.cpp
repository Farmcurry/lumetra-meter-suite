#include "LoudnessHistoryView.h"

namespace lumetra::ui
{
int LoudnessHistoryView::spanPoints() const
{
    static const int seconds[] = { 10, 30, 60, 300, 600 };
    return seconds[juce::jlimit (0, 4, ctx.paramInt (ids::histSpan))] * 10;
}

void LoudnessHistoryView::tick()
{
    auto& h = ctx.engine.getHistory();
    if (h.getGeneration() != lastGeneration)
    {
        lastGeneration = h.getGeneration();
        viewEnd = 0.0;
    }
    if (ctx.paramBool (ids::autoScroll))
        viewEnd = (double) h.getTotal();
    repaint();
}

void LoudnessHistoryView::resized()
{
    auto r = getLocalBounds().toFloat();
    overviewArea = r.removeFromBottom (juce::jmax (ui().px (22.0f), r.getHeight() * 0.13f));
    r.removeFromBottom (ui().px (22.0f)); // time labels
    axisArea = r.removeFromLeft (ui().px (46.0f));
    graphArea = r.withTrimmedRight (ui().px (4.0f));
    overviewArea = overviewArea.withTrimmedLeft (axisArea.getWidth()).withTrimmedRight (ui().px (4.0f));
}

float LoudnessHistoryView::valueToY (float lufs, juce::Rectangle<float> a) const
{
    const float v = relative ? lufs - target : lufs;
    const float t = (scaleTop - v) / (scaleTop - scaleBottom);
    return a.getY() + juce::jlimit (0.0f, 1.0f, t) * a.getHeight();
}

void LoudnessHistoryView::paint (juce::Graphics& g)
{
    auto& h = ctx.engine.getHistory();
    const auto& m = ctx.engine.getMeters();
    target = ctx.target();
    relative = ctx.paramInt (ids::histScale) == choice::relative;
    scaleTop = relative ? 9.0f : 0.0f;
    scaleBottom = relative ? -18.0f : -60.0f;
    const float tol = ctx.param (ids::tolerance);
    const auto ga = graphArea;

    // ---- background + grid ----------------------------------------------------
    g.setColour (colours::track);
    g.fillRoundedRectangle (ga, ui().px (3.0f));

    const float step = relative ? 3.0f : 6.0f;
    const float labelH = ui().textPx (13.0f);
    float lastLabelY = 1.0e6f;
    for (float v = scaleBottom; v <= scaleTop + 0.01f; v += step)
    {
        const float y = valueToY (relative ? v + target : v, ga);
        g.setColour (std::abs (v) < 0.01f && relative ? colours::slateLight : colours::grid);
        g.drawHorizontalLine (juce::roundToInt (y), ga.getX(), ga.getRight());
        if (lastLabelY - juce::jmax (y, labelH * 0.6f) < labelH * 1.05f)
            continue; // no room for this label
        lastLabelY = juce::jmax (y, labelH * 0.6f);
        g.setColour (colours::textDim);
        g.setFont (font (labelH));
        auto labelBox = axisArea.withY (y - labelH * 0.6f).withHeight (labelH * 1.2f);
        if (labelBox.getY() < 0.0f) labelBox.setY (0.0f); // keep the top label fully visible
        g.drawText ((relative && v > 0 ? "+" : "") + juce::String ((int) v), labelBox.reduced (ui().px (4.0f), 0),
                    juce::Justification::centredRight, false);
    }
    g.setColour (colours::textDim);
    g.setFont (font (labelH * 0.85f, true));
    g.drawText (relative ? "LU" : "LUFS", axisArea.withY (ga.getBottom() + ui().px (2.0f)).withHeight (labelH * 1.3f).reduced (ui().px (4.0f), 0),
                juce::Justification::centredRight, false);

    // Tolerance band + target line
    const float yTarget = valueToY (target, ga);
    const float yTolHi = valueToY (target + tol, ga), yTolLo = valueToY (target - tol, ga);
    g.setColour (colours::signal.withAlpha (0.07f));
    g.fillRect (juce::Rectangle<float> (ga.getX(), yTolHi, ga.getWidth(), yTolLo - yTolHi));
    {
        juce::Path dash;
        dash.startNewSubPath (ga.getX(), yTarget);
        dash.lineTo (ga.getRight(), yTarget);
        const float len[] = { ui().px (8.0f), ui().px (5.0f) };
        juce::PathStrokeType (ui().px (1.6f)).createDashedStroke (dash, dash, len, 2);
        g.setColour (colours::accent.withAlpha (0.85f));
        g.fillPath (dash);
        g.setFont (font (labelH * 0.9f, true));
        g.drawText ("TARGET " + juce::String (target, 1), ga.reduced (ui().px (6.0f), 0).withY (yTarget - labelH * 1.3f).withHeight (labelH * 1.2f),
                    juce::Justification::bottomRight, false);
    }

    // ---- data -------------------------------------------------------------------
    const int span = spanPoints();
    const int64_t total = h.getTotal(), oldest = h.getOldest();
    const double end = ctx.paramBool (ids::autoScroll) ? (double) total : viewEnd;
    const double start = end - span;
    const float w = ga.getWidth();
    const int columns = juce::jmax (2, (int) (w / juce::jmax (1.0f, ui().px (1.5f))));

    juce::Path stFill, mLine;
    bool started = false;
    float lastX = ga.getX();

    for (int c = 0; c <= columns; ++c)
    {
        const double i0 = start + (double) span * c / columns;
        const double i1 = start + (double) span * (c + 1) / columns;
        int64_t a = (int64_t) std::floor (i0), b = juce::jmax (a + 1, (int64_t) std::floor (i1));
        a = juce::jmax (a, oldest);
        b = juce::jmin (b, total);
        if (a >= b) { if (started) break; else continue; }

        float sMax = -200.0f, mMax = -200.0f;
        for (int64_t i = a; i < b; ++i)
        {
            sMax = juce::jmax (sMax, h.getShortTerm (i));
            mMax = juce::jmax (mMax, h.getMomentary (i));
        }

        const float x = ga.getX() + w * (float) c / (float) columns;
        const float ys = valueToY (sMax, ga), ym = valueToY (mMax, ga);
        if (! started)
        {
            stFill.startNewSubPath (x, ga.getBottom());
            mLine.startNewSubPath (x, ym);
            started = true;
        }
        else
            mLine.lineTo (x, ym);
        stFill.lineTo (x, ys);
        lastX = x;
    }

    if (started)
    {
        stFill.lineTo (lastX, ga.getBottom());
        stFill.closeSubPath();

        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (ga.toNearestInt());
        g.setGradientFill (juce::ColourGradient (colours::fill.withAlpha (0.38f), 0, ga.getY(),
                                                 colours::fill.withAlpha (0.06f), 0, ga.getBottom(), false));
        g.fillPath (stFill);

        const juce::PathStrokeType stroke (ui().px (1.8f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (colours::signal);
        g.strokePath (mLine, stroke);

        // Above target + tolerance: redraw red.
        g.reduceClipRegion (juce::Rectangle<float> (ga.getX(), ga.getY(), ga.getWidth(), yTolHi - ga.getY()).toNearestInt());
        g.setColour (colours::over);
        g.strokePath (mLine, stroke);
    }

    // Status overlay
    if (! m.integrating)
    {
        const juce::String status = ! ctx.engine.isRunning() ? "AUDIO NOT RUNNING" : ! m.active ? "METERING OFF" : m.paused ? "PAUSED"
                                  : (ctx.paramBool (ids::dawSync) && ! m.hostPlaying) ? "WAITING FOR DAW TRANSPORT" : "";
        if (status.isNotEmpty())
        {
            g.setColour (colours::amber);
            g.setFont (font (labelH, true));
            g.drawText (status, ga.reduced (ui().px (8.0f)), juce::Justification::topLeft, false);
        }
    }
    if (! ctx.paramBool (ids::autoScroll))
    {
        g.setColour (colours::accent);
        g.setFont (font (labelH * 0.9f, true));
        g.drawText ("SCROLL LOCKED  (double-click: live)", ga.reduced (ui().px (8.0f)), juce::Justification::topRight, false);
    }

    // ---- time axis ------------------------------------------------------------
    {
        const float spanSec = span / 10.0f;
        const float tickSec = spanSec <= 10 ? 2.0f : spanSec <= 30 ? 5.0f : spanSec <= 60 ? 10.0f : spanSec <= 300 ? 60.0f : 120.0f;
        const float labelY = ga.getBottom() + ui().px (2.0f);
        g.setFont (font (labelH * 0.9f));
        for (int tick = 0; (float) tick * tickSec <= spanSec + 0.01f; ++tick)
        {
            const float s = (float) tick * tickSec;
            const float x = ga.getRight() - w * s / spanSec;
            g.setColour (colours::grid);
            g.drawVerticalLine (juce::roundToInt (x), ga.getY(), ga.getBottom());
            g.setColour (colours::textDim);
            const auto txt = tick == 0 ? juce::String (ctx.paramBool (ids::autoScroll) ? "now" : "")
                           : (s >= 60 ? "-" + juce::String ((int) s / 60) + "m" : "-" + juce::String ((int) s) + "s");
            // Keep the first / last labels inside the graph.
            const float lw = ui().px (40.0f);
            auto box = juce::Rectangle<float> (x - lw, labelY, lw * 2, labelH * 1.3f);
            auto just = juce::Justification::centred;
            if (box.getRight() > ga.getRight()) { box = box.withRightX (ga.getRight()); just = juce::Justification::centredRight; }
            if (box.getX() < ga.getX())         { box = box.withX (ga.getX());          just = juce::Justification::centredLeft; }
            g.drawText (txt, box, just, false);
        }
    }

    // ---- overview strip -------------------------------------------------------
    const auto ov = overviewArea.reduced (0, ui().px (2.0f));
    g.setColour (colours::track);
    g.fillRoundedRectangle (ov, ui().px (2.0f));
    const int64_t count = total - oldest;
    if (count > 1)
    {
        const int cols = juce::jmax (2, (int) (ov.getWidth() / juce::jmax (1.0f, ui().px (2.0f))));
        juce::Path p;
        p.startNewSubPath (ov.getX(), ov.getBottom());
        for (int c = 0; c < cols; ++c)
        {
            const int64_t a = oldest + count * c / cols, b = juce::jmax (a + 1, oldest + count * (c + 1) / cols);
            float sMax = -200.0f;
            for (int64_t i = a; i < b; i += juce::jmax<int64_t> (1, (b - a) / 64))
                sMax = juce::jmax (sMax, h.getShortTerm (i));
            const float t = juce::jlimit (0.0f, 1.0f, (sMax - (target - 30.0f)) / 40.0f);
            p.lineTo (ov.getX() + ov.getWidth() * c / (cols - 1), ov.getBottom() - t * ov.getHeight());
        }
        p.lineTo (ov.getRight(), ov.getBottom());
        p.closeSubPath();
        g.setColour (colours::fillDim.withAlpha (0.8f));
        g.fillPath (p);

        // visible window
        const float x0 = ov.getX() + ov.getWidth() * (float) ((start - oldest) / (double) count);
        const float x1 = ov.getX() + ov.getWidth() * (float) ((end - oldest) / (double) count);
        auto win = juce::Rectangle<float> (juce::jmax (ov.getX(), x0), ov.getY(), juce::jmax (ui().px (3.0f), juce::jmin (ov.getRight(), x1) - juce::jmax (ov.getX(), x0)), ov.getHeight());
        g.setColour (colours::signal.withAlpha (0.18f));
        g.fillRect (win);
        g.setColour (colours::signal);
        g.drawRect (win, juce::jmax (1.0f, ui().px (1.2f)));
    }
    g.setColour (colours::textDim);
    drawFittedText (g, "ALL", overviewArea.withX (0).withWidth (axisArea.getWidth() - ui().px (4.0f)), juce::Justification::centredRight, labelH * 0.85f, true);
}

void LoudnessHistoryView::disableAutoScroll()
{
    if (ctx.paramBool (ids::autoScroll))
        ctx.setParam (ids::autoScroll, 0.0f);
}

void LoudnessHistoryView::setViewEnd (double newEnd)
{
    auto& h = ctx.engine.getHistory();
    const double lo = juce::jmin ((double) h.getTotal(), (double) h.getOldest() + spanPoints());
    viewEnd = juce::jlimit (lo, (double) h.getTotal(), newEnd);
}

void LoudnessHistoryView::mouseDown (const juce::MouseEvent& e)
{
    dragStartViewEnd = ctx.paramBool (ids::autoScroll) ? (double) ctx.engine.getHistory().getTotal() : viewEnd;

    if (overviewArea.contains (e.position))
    {
        auto& h = ctx.engine.getHistory();
        const double count = (double) (h.getTotal() - h.getOldest());
        const double centre = h.getOldest() + count * (e.position.x - overviewArea.getX()) / overviewArea.getWidth();
        disableAutoScroll();
        setViewEnd (centre + spanPoints() * 0.5);
    }
}

void LoudnessHistoryView::mouseDrag (const juce::MouseEvent& e)
{
    if (! graphArea.contains (e.mouseDownPosition))
        return;
    disableAutoScroll();
    const double pointsPerPixel = spanPoints() / juce::jmax (1.0f, graphArea.getWidth());
    setViewEnd (dragStartViewEnd - e.getDistanceFromDragStartX() * pointsPerPixel);
}

void LoudnessHistoryView::mouseDoubleClick (const juce::MouseEvent&)
{
    ctx.setParam (ids::autoScroll, 1.0f);
}

void LoudnessHistoryView::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const double startEnd = ctx.paramBool (ids::autoScroll) ? (double) ctx.engine.getHistory().getTotal() : viewEnd;
    disableAutoScroll();
    const float delta = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
    setViewEnd (startEnd - delta * spanPoints() * 0.25);
}
} // namespace lumetra::ui
