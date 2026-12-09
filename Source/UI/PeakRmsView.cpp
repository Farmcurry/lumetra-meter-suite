#include "PeakRmsView.h"

namespace lumetra::ui
{
static constexpr float kTopDb = 3.0f, kBottomDb = -60.0f;

float PeakRmsView::dbToPosition (float db, bool nonLinear) noexcept
{
    if (! nonLinear)
        return juce::jlimit (0.0f, 1.0f, (db - kBottomDb) / (kTopDb - kBottomDb));

    // IEC 60268-18 style deflection (more resolution near the top), extended to +3 dB.
    float d;
    if      (db < -70.0f) d = 0.0f;
    else if (db < -60.0f) d = (db + 70.0f) * 0.0025f;
    else if (db < -50.0f) d = (db + 60.0f) * 0.005f + 0.025f;
    else if (db < -40.0f) d = (db + 50.0f) * 0.0075f + 0.075f;
    else if (db < -30.0f) d = (db + 40.0f) * 0.015f + 0.15f;
    else if (db < -20.0f) d = (db + 30.0f) * 0.02f + 0.3f;
    else                  d = (db + 20.0f) * 0.025f + 0.5f;
    const float lo = 0.025f; // position of -60 dB
    return juce::jlimit (0.0f, 1.0f, (d - lo) / (1.075f - lo));
}

void PeakRmsView::tick()
{
    const auto& m = ctx.engine.getMeters();
    if (m.numChannels != namesForChannels || ! juce::approximatelyEqual (m.sampleRate, namesForRate))
    {
        channelNames = ctx.engine.getChannelNames();
        namesForChannels = m.numChannels;
        namesForRate = m.sampleRate;
    }
    repaint();
}

void PeakRmsView::paint (juce::Graphics& g)
{
    const auto& m = ctx.engine.getMeters();
    const bool nonLinear = ctx.paramInt (ids::meterScale) == choice::nonLinear;
    const bool tpMode = ctx.paramBool (ids::tpMode);
    const float overDb = tpMode ? ctx.param (ids::tpLimit) : -0.1f;
    const int n = juce::jlimit (1, dsp::kMaxChannels, m.numChannels);

    auto r = getLocalBounds().toFloat();
    const float rowH = ui().readoutPx (21.0f) * (n > 2 ? 0.75f : 1.0f);
    auto readouts = r.removeFromBottom (rowH * 4.5f);
    auto labels = r.removeFromTop (ui().textPx (20.0f));
    auto scale = r.removeFromLeft (ui().px (44.0f));
    auto bars = r.withTrimmedRight (ui().px (4.0f));

    auto yFor = [&] (float db) { return bars.getBottom() - dbToPosition (db, nonLinear) * bars.getHeight(); };

    // ---- scale ------------------------------------------------------------------
    const float marks[] = { 3, 0, -1, -2, -3, -4, -6, -8, -10, -12, -15, -18, -21, -24, -30, -36, -40, -50, -60 };
    const float markH = ui().textPx (13.0f);
    g.setFont (font (markH));
    float lastLabelY = -1.0e6f;
    for (float db : marks)
    {
        const float y = yFor (db);
        g.setColour (colours::grid);
        g.drawHorizontalLine (juce::roundToInt (y), bars.getX(), bars.getRight());
        if (y - lastLabelY < markH * 1.05f)
            continue; // skip labels that would overlap (short bars / non-linear top)
        lastLabelY = y;
        g.setColour (db >= 0 ? colours::over.withAlpha (0.8f) : colours::textDim);
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), scale.withY (y - markH * 0.6f).withHeight (markH * 1.2f).withTrimmedRight (ui().px (4.0f)),
                    juce::Justification::centredRight, false);
    }

    // ---- bars ---------------------------------------------------------------------
    const float slot = bars.getWidth() / (float) n;
    const float barW = juce::jmin (slot * 0.8f, ui().px (130.0f));
    const float yAmber = yFor (-6.0f), yOver = yFor (overDb);

    for (int ch = 0; ch < n; ++ch)
    {
        const auto& c = m.channels[(size_t) ch];
        const float cx = bars.getX() + slot * (ch + 0.5f);
        auto track = juce::Rectangle<float> (cx - barW * 0.5f, bars.getY(), barW, bars.getHeight());

        g.setColour (colours::track);
        g.fillRect (track);

        const float peak = tpMode ? c.truePeakDb : c.peakDb;
        const float hold = tpMode ? c.truePeakHoldDb : c.peakHoldDb;
        const float yPeak = yFor (peak);
        // Colour zones: green up to -6 dB, amber up to the over threshold, red above.
        // The peak bar is drawn translucent at full width, the RMS bar solid and narrower.
        auto fillZones = [&] (juce::Rectangle<float> column, float yLevel, float alpha)
        {
            auto zone = [&] (float yTop, float yBottom, juce::Colour col)
            {
                const float top = juce::jmax (yTop, yLevel);
                if (top < yBottom)
                    g.setColour (col.withAlpha (alpha)), g.fillRect (column.withTop (top).withBottom (yBottom));
            };
            zone (yAmber, column.getBottom(), colours::signal);
            zone (yOver, yAmber, colours::amber);
            zone (column.getY(), yOver, colours::over);
        };
        fillZones (track, yPeak, 0.35f);                                                         // peak: translucent, full width
        fillZones (track.withSizeKeepingCentre (barW * 0.56f, track.getHeight()), yFor (c.rmsDb), 0.95f); // RMS: solid, inner

        // Peak hold
        if (hold > kBottomDb && ctx.param (ids::peakHold) > 0.0f)
        {
            g.setColour (hold >= overDb ? colours::over : juce::Colours::white);
            g.fillRect (track.withHeight (juce::jmax (2.0f, ui().px (3.0f))).withY (yFor (hold) - ui().px (1.5f)));
        }

        g.setColour (colours::panelBorder);
        g.drawRect (track, 1.0f);

        g.setColour (colours::fill);
        drawFittedText (g, channelNames[ch].isNotEmpty() ? channelNames[ch] : juce::String (ch + 1),
                        labels.withX (cx - slot * 0.5f).withWidth (slot), juce::Justification::centred, labels.getHeight() * 0.85f, true);
    }

    // ---- numeric readouts -------------------------------------------------------
    const char* rowNames[] = { tpMode ? "TP" : "PEAK", "MAX", "RMS", "MAX" };
    auto rowArea = readouts.withTrimmedTop (rowH * 0.3f);
    for (int row = 0; row < 4; ++row)
    {
        auto line = rowArea.removeFromTop (rowH);
        g.setColour (colours::textDim);
        drawFittedText (g, rowNames[row], line.withWidth (scale.getWidth()).withTrimmedRight (ui().px (4.0f)), juce::Justification::centredRight, rowH * 0.62f, true);

        for (int ch = 0; ch < n; ++ch)
        {
            const auto& c = m.channels[(size_t) ch];
            const float v = row == 0 ? (tpMode ? c.truePeakDb : c.peakDb)
                          : row == 1 ? (tpMode ? c.truePeakMaxDb : c.peakMaxDb)
                          : row == 2 ? c.rmsDb : c.rmsMaxDb;
            const bool over = row < 2 && v >= overDb;
            const float cx = bars.getX() + slot * (ch + 0.5f);
            g.setColour (over ? colours::over : row % 2 == 0 ? colours::text : colours::fill);
            drawFittedText (g, formatDb (v), juce::Rectangle<float> (cx - slot * 0.5f, line.getY(), slot, line.getHeight()),
                            juce::Justification::centred, rowH * 0.9f, true, true);
        }
    }
}
} // namespace lumetra::ui
