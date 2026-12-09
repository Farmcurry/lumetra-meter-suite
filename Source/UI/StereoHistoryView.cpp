#include "StereoHistoryView.h"

namespace lumetra::ui
{
namespace
{
    const juce::Colour leftColour  { 0xff7fc86a }; // green: left louder
    const juce::Colour rightColour { 0xffe0675a }; // coral: right louder
} // namespace

int StereoHistoryView::spanPoints() const
{
    static const int seconds[] = { 10, 30, 60, 300, 600 };
    return (int) (seconds[juce::jlimit (0, 4, ctx.paramInt (ids::stHistSpan))] * dsp::StereoHistory::pointsPerSecond);
}

float StereoHistoryView::balanceRange() const
{
    static const float ranges[] = { 3.0f, 6.0f, 12.0f };
    return ranges[juce::jlimit (0, 2, ctx.paramInt (ids::stBalRange))];
}

void StereoHistoryView::paint (juce::Graphics& g)
{
    auto& h = ctx.engine.getStereoHistory();
    const float labelH = ui().textPx (12.5f);
    const float range = balanceRange();
    const int span = spanPoints();
    const int64_t total = h.getTotal(), oldest = h.getOldest();
    const double start = (double) total - span;

    // ---- areas ------------------------------------------------------------------
    auto r = getLocalBounds().toFloat();
    auto timeAxis = r.removeFromBottom (labelH * 1.5f);
    auto axis = r.removeFromLeft (ui().px (46.0f));
    juce::ignoreUnused (axis);
    const float gap = ui().px (10.0f);
    balanceArea = r.removeFromTop ((r.getHeight() - gap) * 0.55f).withTrimmedTop (labelH * 1.4f);
    r.removeFromTop (gap);
    corrArea = r.withTrimmedTop (labelH * 1.4f);

    const float w = balanceArea.getWidth();
    const int columns = juce::jmax (2, (int) (w / juce::jmax (1.0f, ui().px (1.5f))));
    const float colW = w / (float) columns;
    auto colX = [&] (int c) { return balanceArea.getX() + colW * (float) c; };

    // ---- backgrounds, grids, labels ---------------------------------------------
    for (auto* area : { &balanceArea, &corrArea })
    {
        g.setColour (colours::track);
        g.fillRoundedRectangle (*area, ui().px (3.0f));
    }

    // time grid (shared)
    const float spanSec = (float) span / (float) dsp::StereoHistory::pointsPerSecond;
    const float tickSec = spanSec <= 10 ? 2.0f : spanSec <= 30 ? 5.0f : spanSec <= 60 ? 10.0f : spanSec <= 300 ? 60.0f : 120.0f;
    g.setFont (font (labelH * 0.9f));
    for (int tick = 0; (float) tick * tickSec <= spanSec + 0.01f; ++tick)
    {
        const float s = (float) tick * tickSec;
        const float x = balanceArea.getRight() - w * s / spanSec;
        g.setColour (colours::grid);
        g.drawVerticalLine (juce::roundToInt (x), balanceArea.getY(), balanceArea.getBottom());
        g.drawVerticalLine (juce::roundToInt (x), corrArea.getY(), corrArea.getBottom());
        g.setColour (colours::textDim);
        const auto txt = tick == 0 ? juce::String ("now") : (s >= 60 ? "-" + juce::String ((int) s / 60) + "m" : "-" + juce::String ((int) s) + "s");
        auto box = juce::Rectangle<float> (x - 40, timeAxis.getY(), 80, timeAxis.getHeight());
        auto just = juce::Justification::centred;
        if (box.getRight() > balanceArea.getRight()) { box = box.withRightX (balanceArea.getRight()); just = juce::Justification::centredRight; }
        if (box.getX() < balanceArea.getX())         { box = box.withX (balanceArea.getX());          just = juce::Justification::centredLeft; }
        g.drawText (txt, box, just);
    }

    // balance grid
    const float bMid = balanceArea.getCentreY();
    auto balToY = [&] (float db) { return bMid - juce::jlimit (-1.0f, 1.0f, db / range) * balanceArea.getHeight() * 0.5f; };
    for (float d : { -range, -range * 0.5f, range * 0.5f, range })
    {
        g.setColour (colours::grid);
        g.drawHorizontalLine (juce::roundToInt (balToY (d)), balanceArea.getX(), balanceArea.getRight());
        g.setColour (colours::textDim);
        g.drawText (range < 4.0f ? juce::String (std::abs (d), 1) : juce::String (juce::roundToInt (std::abs (d))),
                    juce::Rectangle<float> (0, balToY (d) - labelH * 0.6f, balanceArea.getX() - ui().px (5.0f), labelH * 1.2f), juce::Justification::centredRight);
    }
    g.setColour (colours::fillDim);
    g.drawHorizontalLine (juce::roundToInt (bMid), balanceArea.getX(), balanceArea.getRight());
    g.setFont (font (labelH, true));
    g.setColour (leftColour);
    g.drawText ("L", juce::Rectangle<float> (0, balanceArea.getY(), balanceArea.getX() - ui().px (24.0f), labelH * 1.3f), juce::Justification::centredRight);
    g.setColour (rightColour);
    g.drawText ("R", juce::Rectangle<float> (0, balanceArea.getBottom() - labelH * 1.3f, balanceArea.getX() - ui().px (24.0f), labelH * 1.3f), juce::Justification::centredRight);

    // correlation grid
    auto corrToY = [&] (float c) { return corrArea.getCentreY() - juce::jlimit (-1.0f, 1.0f, c) * corrArea.getHeight() * 0.5f * 0.94f; };
    g.setFont (font (labelH * 0.9f));
    const char* corrLabels[] = { "-1", "-.5", "0", "+.5", "+1" };
    for (int i = 0; i < 5; ++i)
    {
        const float c = -1.0f + 0.5f * (float) i;
        g.setColour (i == 2 ? colours::fillDim : colours::grid);
        g.drawHorizontalLine (juce::roundToInt (corrToY (c)), corrArea.getX(), corrArea.getRight());
        g.setColour (colours::textDim);
        const char* txt = corrLabels[i];
        g.drawText (txt, juce::Rectangle<float> (0, corrToY (c) - labelH * 0.6f, corrArea.getX() - ui().px (5.0f), labelH * 1.2f), juce::Justification::centredRight);
    }

    // ---- data -----------------------------------------------------------------------
    juce::RectangleList<float> leftBars, rightBars;
    juce::Path corrLine;
    juce::RectangleList<float> corrBand;
    bool lineStarted = false;
    float latestBal = std::numeric_limits<float>::quiet_NaN(), latestCorr = latestBal;

    for (int c = 0; c < columns; ++c)
    {
        int64_t a = (int64_t) std::floor (start + (double) span * c / columns);
        int64_t b = juce::jmax (a + 1, (int64_t) std::floor (start + (double) span * (c + 1) / columns));
        a = juce::jmax (a, oldest);
        b = juce::jmin (b, total);
        if (a >= b) { lineStarted = false; continue; }

        float maxLeft = 0.0f, maxRight = 0.0f, cMin = 2.0f, cMax = -2.0f, cSum = 0.0f;
        int n = 0;
        for (int64_t i = a; i < b; ++i)
        {
            const float bal = h.getBalance (i), cor = h.getCorrelation (i);
            if (std::isnan (bal)) continue;
            maxLeft = juce::jmax (maxLeft, -bal);   // bal < 0: left louder
            maxRight = juce::jmax (maxRight, bal);
            cMin = juce::jmin (cMin, cor);
            cMax = juce::jmax (cMax, cor);
            cSum += cor;
            ++n;
            latestBal = bal;
            latestCorr = cor;
        }
        if (n == 0) { lineStarted = false; continue; } // silence: leave a gap

        const float x = colX (c), bw = juce::jmax (1.0f, colW * 0.8f);
        // Left-louder bars rise above the centre line, right-louder bars hang below it.
        const float halfH = balanceArea.getHeight() * 0.5f;
        const float upH   = juce::jmin (1.0f, maxLeft / range) * halfH;
        const float downH = juce::jmin (1.0f, maxRight / range) * halfH;
        if (upH > 0.0f)   leftBars.addWithoutMerging ({ x, bMid - upH, bw, upH });
        if (downH > 0.0f) rightBars.addWithoutMerging ({ x, bMid, bw, downH });

        const float y = corrToY (cSum / (float) n);
        corrBand.addWithoutMerging ({ x, corrToY (cMax), juce::jmax (1.0f, colW), juce::jmax (1.0f, corrToY (cMin) - corrToY (cMax)) });
        if (! lineStarted) { corrLine.startNewSubPath (x, y); lineStarted = true; }
        else corrLine.lineTo (x + colW * 0.5f, y);
    }

    g.setColour (leftColour);
    g.fillRectList (leftBars);
    g.setColour (rightColour);
    g.fillRectList (rightBars);

    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (corrArea.toNearestInt());
        const float zeroY = corrToY (0.0f);
        const juce::PathStrokeType stroke (juce::jmax (1.2f, ui().px (1.8f)), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        // band + line in green above zero ...
        {
            juce::Graphics::ScopedSaveState above (g);
            g.reduceClipRegion (juce::Rectangle<float> (corrArea.getX(), corrArea.getY(), corrArea.getWidth(), zeroY - corrArea.getY()).toNearestInt());
            g.setColour (colours::signal.withAlpha (0.18f));
            g.fillRectList (corrBand);
            g.setColour (colours::signal);
            g.strokePath (corrLine, stroke);
        }
        // ... and red below zero (out-of-phase content)
        {
            juce::Graphics::ScopedSaveState below (g);
            g.reduceClipRegion (juce::Rectangle<float> (corrArea.getX(), zeroY, corrArea.getWidth(), corrArea.getBottom() - zeroY).toNearestInt());
            g.setColour (colours::over.withAlpha (0.2f));
            g.fillRectList (corrBand);
            g.setColour (colours::over);
            g.strokePath (corrLine, stroke);
        }
    }

    // ---- titles with the newest values --------------------------------------------
    auto title = [&] (juce::Rectangle<float> area, const juce::String& name, const juce::String& value, juce::Colour valueColour)
    {
        auto row = area.withHeight (labelH * 1.4f).translated (0, -labelH * 1.4f);
        g.setFont (font (labelH, true));
        g.setColour (colours::textDim);
        g.drawText (name, row, juce::Justification::centredLeft);
        g.setColour (valueColour);
        g.setFont (numericFont (labelH * 1.25f));
        g.drawText (value, row, juce::Justification::centredRight);
    };
    const bool haveBal = ! std::isnan (latestBal);
    title (balanceArea, "POWER BALANCE",
           ! haveBal ? juce::String ("--") : std::abs (latestBal) < 0.05f ? juce::String ("CENTRE")
                                           : (latestBal < 0 ? "L " : "R ") + juce::String (std::abs (latestBal), 1) + " dB",
           ! haveBal ? colours::textDim : std::abs (latestBal) < 0.05f ? colours::text : latestBal < 0 ? leftColour : rightColour);
    title (corrArea, "CORRELATION",
           std::isnan (latestCorr) ? juce::String ("--") : (latestCorr > 0 ? "+" : "") + juce::String (latestCorr, 2),
           std::isnan (latestCorr) ? colours::textDim : latestCorr < 0 ? colours::over : colours::text);

    // ---- hover read-out ------------------------------------------------------------
    if ((balanceArea.contains (hover) || corrArea.contains (hover)) && total > 0)
    {
        const int64_t idx = (int64_t) std::floor (start + span * (hover.x - balanceArea.getX()) / w);
        g.setColour (colours::text.withAlpha (0.35f));
        g.drawVerticalLine (juce::roundToInt (hover.x), balanceArea.getY(), balanceArea.getBottom());
        g.drawVerticalLine (juce::roundToInt (hover.x), corrArea.getY(), corrArea.getBottom());

        juce::String text;
        if (idx >= oldest && idx < total && ! std::isnan (h.getBalance (idx)))
        {
            const float bal = h.getBalance (idx), cor = h.getCorrelation (idx);
            const double ago = (double) (total - idx) / dsp::StereoHistory::pointsPerSecond;
            text = "-" + juce::String (ago, 1) + " s   "
                 + (std::abs (bal) < 0.05f ? juce::String ("centre") : (bal < 0 ? "L " : "R ") + juce::String (std::abs (bal), 1) + " dB")
                 + "   corr " + (cor > 0 ? "+" : "") + juce::String (cor, 2);
        }
        else
            text = "no signal";

        const float th = ui().textPx (20.0f);
        const float tw = juce::GlyphArrangement::getStringWidth (font (th * 0.72f, true), text) + th;
        auto box = juce::Rectangle<float> (tw, th).withPosition (hover.x + ui().px (12.0f), hover.y - th - ui().px (6.0f));
        if (box.getRight() > balanceArea.getRight()) box.setX (hover.x - tw - ui().px (12.0f));
        if (box.getY() < 0) box.setY (hover.y + ui().px (12.0f));
        g.setColour (colours::background.withAlpha (0.9f));
        g.fillRoundedRectangle (box, ui().px (3.0f));
        g.setColour (colours::text);
        g.setFont (font (th * 0.72f, true));
        g.drawText (text, box, juce::Justification::centred);
    }
}
} // namespace lumetra::ui
