#include "GoniometerView.h"

namespace lumetra::ui
{
/*
    Visual design: a large circular "phosphor" scope.
      * graticule: outer ring with rim ticks every 15 degrees (longer at the
        L / M / R / S axes), a faint half-scale ring and faint axes;
      * trace: each dot is drawn twice - a soft wide glow and a sharp core -
        with older frames fading out (persistence);
      * below: a slim correlation bar with a large numeric read-out and the
        L/R balance in dB.
*/
static const juce::Colour phosphor { 0xffefeadf }; // warm white trace

GoniometerView::GoniometerView (ViewContext& c) : MeterView (c)
{
    for (auto& l : layers)
        l.pts.resize (maxPointsPerLayer);
    rects.ensureStorageAllocated (maxPointsPerLayer);
}

void GoniometerView::tick()
{
    // New layer for this frame: drain the FIFO, decimate to maxPointsPerLayer.
    newestLayer = (newestLayer + 1) % maxLayers;
    auto& layer = layers[(size_t) newestLayer];
    layer.count = 0;

    auto& fifo = ctx.engine.getGonioFifo();
    const int items = fifo.getNumReady();
    const int totalPts = items * dsp::kGonioBlock;
    const int stride = juce::jmax (1, (totalPts + maxPointsPerLayer - 1) / maxPointsPerLayer);
    float peak = 0.0f;
    int idx = 0;

    while (const float* item = fifo.beginRead())
    {
        const int n = (int) item[0];
        for (int i = 0; i < n; ++i, ++idx)
        {
            const float l = item[1 + 2 * i], r = item[2 + 2 * i];
            // 45-degree rotation: x = side, y = mid (mono = vertical line)
            const float x = (r - l) * 0.5f, y = (l + r) * 0.5f;
            peak = juce::jmax (peak, std::abs (x), std::abs (y));
            if (idx % stride == 0 && layer.count < maxPointsPerLayer)
                layer.pts[(size_t) layer.count++] = { x, y };
        }
        fifo.endRead();
    }

    // Auto gain: fast attack, slow release, floor at -40 dBFS so noise isn't blown up.
    const float coeff = peak > agcEnvelope ? 0.5f : 0.02f;
    agcEnvelope += coeff * (peak - agcEnvelope);
    agcEnvelope = juce::jmax (agcEnvelope, 0.01f);
    gain = ctx.paramBool (ids::gonioAutoGain) ? juce::jlimit (1.0f, 100.0f, 0.85f / agcEnvelope) : 1.0f;

    repaint();
}

void GoniometerView::paint (juce::Graphics& g)
{
    const auto& m = ctx.engine.getMeters();
    auto r = getLocalBounds().toFloat();
    const float labelH = ui().textPx (13.0f);

    // Landscape panels: meter column (correlation + balance) on the right, scope fills
    // the height. Portrait panels: the two meters stack underneath the scope.
    const bool landscape = r.getWidth() > r.getHeight() * 1.2f;
    auto meters = landscape ? r.removeFromRight (juce::jmax (r.getWidth() - r.getHeight() - labelH * 2.0f, r.getWidth() * 0.4f))
                            : r.removeFromBottom (ui().readoutPx (120.0f));
    meters = meters.reduced (ui().px (8.0f), 0);
    const float side = juce::jmin (r.getWidth(), r.getHeight()) - labelH * 3.0f;
    auto scope = r.withSizeKeepingCentre (side, side);
    const auto c = scope.getCentre();
    const float radius = side * 0.5f;
    const float pi = juce::MathConstants<float>::pi;
    auto polar = [&] (float angleFromTop, float rr) { return c + juce::Point<float> (std::sin (angleFromTop) * rr, -std::cos (angleFromTop) * rr); };

    // ---- graticule ------------------------------------------------------------
    g.setColour (colours::track);
    g.fillEllipse (scope);

    g.setColour (colours::grid.brighter (0.15f));
    {
        juce::Path half;
        half.addEllipse (scope.reduced (radius * 0.5f));
        const float dash[] = { ui().px (3.0f), ui().px (4.0f) };
        juce::PathStrokeType (1.0f).createDashedStroke (half, half, dash, 2);
        g.fillPath (half);
    }
    for (float a : { 0.0f, pi * 0.25f, pi * 0.5f, pi * 0.75f })
        g.drawLine ({ polar (a, radius), polar (a + pi, radius) }, 1.0f);

    // rim ticks every 15 degrees, long ticks on the axes
    for (int i = 0; i < 24; ++i)
    {
        const float a = (float) i * pi / 12.0f;
        const bool axis = i % 3 == 0; // every 45 degrees: M, L, R, S axes
        const float len = axis ? radius * 0.07f : radius * 0.035f;
        g.setColour (axis ? colours::fillDim : colours::grid.brighter (0.3f));
        g.drawLine ({ polar (a, radius - len), polar (a, radius) }, axis ? 1.6f : 1.0f);
    }
    g.setColour (colours::fillDim);
    g.drawEllipse (scope, juce::jmax (1.0f, ui().px (1.5f)));

    // axis labels outside the rim
    g.setColour (colours::textDim);
    g.setFont (font (labelH, true));
    auto label = [&] (const char* t, float a)
    {
        g.drawText (t, juce::Rectangle<float> (labelH * 2.4f, labelH * 1.3f).withCentre (polar (a, radius + labelH * 0.85f)), juce::Justification::centred);
    };
    label ("M", 0.0f);
    label ("L", -pi * 0.25f);
    label ("R", pi * 0.25f);
    label ("-S", -pi * 0.5f);
    label ("+S", pi * 0.5f);

    // ---- phosphor trace -----------------------------------------------------------
    const int fps = ctx.paramInt (ids::fps) == 0 ? 30 : 60;
    const int numLayers = juce::jlimit (1, maxLayers, juce::roundToInt (ctx.param (ids::gonioDecay) * fps));
    const float core = juce::jmax (1.0f, ui().px (1.6f));
    const float glow = core * 3.2f;
    const float k = radius * gain;

    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addEllipse (scope);
        g.reduceClipRegion (clip);

        for (int pass = 0; pass < 2; ++pass)
        {
            const float size = pass == 0 ? glow : core;
            for (int age = numLayers - 1; age >= 0; --age)
            {
                const auto& layer = layers[(size_t) ((newestLayer - age + maxLayers) % maxLayers)];
                if (layer.count == 0) continue;

                rects.clear();
                for (int i = 0; i < layer.count; ++i)
                {
                    const auto p = layer.pts[(size_t) i];
                    rects.addWithoutMerging ({ c.x + p.x * k - size * 0.5f, c.y - p.y * k - size * 0.5f, size, size });
                }
                const float t = 1.0f - (float) age / (float) numLayers;
                g.setColour (phosphor.withAlpha (pass == 0 ? 0.06f * t : 0.85f * t * t));
                g.fillRectList (rects);
            }
        }
    }

    if (ctx.paramBool (ids::gonioAutoGain))
    {
        g.setColour (colours::textDim.withAlpha (0.8f));
        g.setFont (font (labelH * 0.9f));
        g.drawText ("AGC +" + juce::String (juce::roundToInt (20.0f * std::log10 (gain))) + " dB",
                    getLocalBounds().toFloat().withTrimmedRight (ui().px (4.0f)).removeFromTop (labelH * 1.4f), juce::Justification::centredRight);
    }

    // ---- correlation (top half) + L/R balance (bottom half) ------------------------
    auto corrArea = meters.removeFromTop (meters.getHeight() * 0.48f);
    meters.removeFromTop (ui().px (6.0f));
    drawCorrelation (g, corrArea, m.correlation);
    drawBalance (g, meters, m.balance);
}

//==============================================================================
void GoniometerView::drawCorrelation (juce::Graphics& g, juce::Rectangle<float> area, float v)
{
    const float labelH = ui().textPx (13.0f);
    auto title = area.removeFromTop (labelH * 1.4f);
    auto value = area.removeFromRight (area.getWidth() * 0.36f);
    auto bar = area.withSizeKeepingCentre (area.getWidth() - ui().px (8.0f), juce::jmin (area.getHeight() * 0.32f, ui().px (22.0f)));
    auto toX = [&] (float t) { return bar.getX() + (t + 1.0f) * 0.5f * bar.getWidth(); };

    g.setColour (colours::textDim);
    g.setFont (font (labelH, true));
    g.drawText ("CORRELATION", title, juce::Justification::centredLeft);

    g.setColour (colours::track);
    g.fillRoundedRectangle (bar, bar.getHeight() * 0.5f);
    const float x = toX (v);
    g.setColour (v < 0.0f ? colours::over : v < 0.3f ? colours::amber : colours::signal);
    g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (x, toX (0)), bar.getY(), juce::jmax (2.0f, std::abs (x - toX (0))), bar.getHeight()),
                            bar.getHeight() * 0.5f);
    g.setColour (colours::text);
    g.fillRect (juce::Rectangle<float> (ui().px (2.5f), bar.getHeight() + ui().px (8.0f)).withCentre ({ x, bar.getCentreY() }));

    g.setFont (font (labelH * 0.9f));
    const char* tickText[] = { "-1", "-.5", "0", "+.5", "+1" };
    for (int i = 0; i < 5; ++i)
    {
        const float tx = toX (-1.0f + 0.5f * (float) i);
        g.setColour (colours::fillDim);
        g.drawVerticalLine (juce::roundToInt (tx), bar.getBottom() + ui().px (1.0f), bar.getBottom() + ui().px (5.0f));
        g.setColour (colours::textDim);
        g.drawText (tickText[i], juce::Rectangle<float> (labelH * 2.4f, labelH * 1.2f).withCentre ({ tx, bar.getBottom() + ui().px (5.0f) + labelH * 0.7f }),
                    juce::Justification::centred);
    }

    g.setColour (v < 0.0f ? colours::over : colours::text);
    drawFittedText (g, (v > 0 ? "+" : "") + juce::String (v, 2), value, juce::Justification::centred, ui().readoutPx (34.0f), true, true);
}

void GoniometerView::drawBalance (juce::Graphics& g, juce::Rectangle<float> area, float balance)
{
    /*  Large L/R balance meter. The engine's balance is (R - L) / (R + L) in energy
        (300 ms average); in dB that is 10 log10 (R / L). The scale is compressed
        logarithmically so 1-3 dB imbalances - the ones that matter - are easy to see:
        1 dB is about a quarter of the way out, 12 dB is the end stop.  */
    const float labelH = ui().textPx (13.0f);
    const float b = juce::jlimit (-0.9999f, 0.9999f, balance);
    const float db = 10.0f * std::log10 ((1.0f + b) / (1.0f - b));       // > 0: right louder
    const float mag = std::abs (db);
    auto dbToPos = [] (float d) { return (d < 0 ? -1.0f : 1.0f) * juce::jmin (1.0f, std::log1p (std::abs (d)) / std::log1p (12.0f)); };

    const auto stateColour = mag < 1.0f ? colours::signal : mag < 3.0f ? colours::amber : colours::over;

    // Title row: label on the left, big numeric read-out on the right.
    auto titleRow = area.removeFromTop (juce::jmin (area.getHeight() * 0.42f, ui().readoutPx (38.0f)));
    g.setColour (colours::textDim);
    g.setFont (font (labelH, true));
    g.drawText ("L / R BALANCE", titleRow.withHeight (labelH * 1.4f), juce::Justification::centredLeft);

    auto value = titleRow.removeFromRight (titleRow.getWidth() * 0.55f);
    const juce::String readout = mag < 0.05f ? juce::String ("CENTRE") : (db < 0 ? "L " : "R ") + juce::String (mag, 1) + " dB";
    g.setColour (mag < 1.0f ? colours::text : stateColour);
    drawFittedText (g, readout, value, juce::Justification::centredRight, ui().readoutPx (32.0f), true, true);

    area.removeFromBottom (labelH * 1.5f); // room for the dB tick labels
    // Big L and R letters at the ends; the louder side lights up.
    const float letterW = ui().readoutPx (30.0f);
    auto lArea = area.removeFromLeft (letterW);
    auto rArea = area.removeFromRight (letterW);
    const float leftLit = juce::jlimit (0.0f, 1.0f, -db / 3.0f), rightLit = juce::jlimit (0.0f, 1.0f, db / 3.0f);
    g.setColour (colours::textDim.interpolatedWith (colours::text, leftLit));
    drawFittedText (g, "L", lArea, juce::Justification::centred, ui().readoutPx (30.0f), true);
    g.setColour (colours::textDim.interpolatedWith (colours::text, rightLit));
    drawFittedText (g, "R", rArea, juce::Justification::centred, ui().readoutPx (30.0f), true);

    // The bar
    auto bar = area.withSizeKeepingCentre (area.getWidth() - ui().px (8.0f), juce::jmin (area.getHeight() * 0.8f, ui().px (36.0f)));
    auto toX = [&] (float d) { return bar.getCentreX() + dbToPos (d) * bar.getWidth() * 0.5f; };

    g.setColour (colours::track);
    g.fillRoundedRectangle (bar, ui().px (3.0f));
    // +-1 dB "centred" zone
    g.setColour (colours::signal.withAlpha (0.12f));
    g.fillRect (juce::Rectangle<float> (toX (-1.0f), bar.getY(), toX (1.0f) - toX (-1.0f), bar.getHeight()));

    const float x = toX (db);
    g.setColour (stateColour);
    g.fillRect (juce::Rectangle<float> (juce::jmin (x, bar.getCentreX()), bar.getY() + bar.getHeight() * 0.15f,
                                        juce::jmax (ui().px (2.0f), std::abs (x - bar.getCentreX())), bar.getHeight() * 0.7f));
    g.setColour (colours::fill);
    g.drawVerticalLine (juce::roundToInt (bar.getCentreX()), bar.getY() - ui().px (3.0f), bar.getBottom() + ui().px (3.0f));
    g.setColour (colours::text);
    g.fillRect (juce::Rectangle<float> (ui().px (3.0f), bar.getHeight() + ui().px (10.0f)).withCentre ({ x, bar.getCentreY() }));

    // dB ticks: 1, 3, 6, 12 each side
    g.setFont (font (labelH * 0.9f));
    for (float t : { -12.0f, -6.0f, -3.0f, -1.0f, 1.0f, 3.0f, 6.0f, 12.0f })
    {
        const float tx = toX (t);
        g.setColour (colours::fillDim);
        g.drawVerticalLine (juce::roundToInt (tx), bar.getBottom() + ui().px (1.0f), bar.getBottom() + ui().px (5.0f));
        g.setColour (colours::textDim);
        g.drawText (juce::String ((int) std::abs (t)), juce::Rectangle<float> (labelH * 2.0f, labelH * 1.2f).withCentre ({ tx, bar.getBottom() + ui().px (5.0f) + labelH * 0.7f }),
                    juce::Justification::centred);
    }
}
} // namespace lumetra::ui
