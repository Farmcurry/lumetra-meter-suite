#include "SpectrumView.h"
#include "DSP/ThirdOctaveBank.h"

namespace lumetra::ui
{
static constexpr double kFMin = 20.0, kFMax = 20000.0;

juce::String SpectrumView::noteName (double f)
{
    if (f <= 0.0) return {};
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
    const int nearest = (int) std::lround (midi);
    const int cents = (int) std::lround ((midi - nearest) * 100.0);
    const int octave = nearest / 12 - 1;
    return juce::String (names[((nearest % 12) + 12) % 12]) + juce::String (octave) + " " + (cents >= 0 ? "+" : "") + juce::String (cents) + "c";
}

juce::String SpectrumView::formatFrequency (double f)
{
    return f >= 1000.0 ? juce::String (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz" : juce::String (f, f < 100.0 ? 1 : 0) + " Hz";
}

void SpectrumView::resized()
{
    auto r = getLocalBounds().toFloat();
    r.removeFromBottom (ui().textPx (20.0f));
    r.removeFromLeft (ui().px (40.0f));
    plot = r.withTrimmedRight (ui().px (6.0f)).withTrimmedTop (ui().px (4.0f));
}

float SpectrumView::freqToX (double f) const noexcept
{
    return plot.getX() + plot.getWidth() * (float) (std::log (f / kFMin) / std::log (kFMax / kFMin));
}

double SpectrumView::xToFreq (float x) const noexcept
{
    return kFMin * std::pow (kFMax / kFMin, (double) ((x - plot.getX()) / plot.getWidth()));
}

float SpectrumView::dbToY (float db) const noexcept
{
    return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, (maxDb - db) / (maxDb - minDb));
}

float SpectrumView::slopeAt (double f) const noexcept
{
    static const float slopes[] = { 0.0f, 3.0f, 4.5f };
    return slopes[juce::jlimit (0, 2, ctx.paramInt (ids::fftSlope))] * (float) std::log2 (f / 1000.0);
}

float SpectrumView::traceValueAt (int trace, double f0, double f1, const dsp::SpectrumSnapshot& s) const noexcept
{
    const auto& v = trace < 0 ? s.peakDb : s.traceDb[(size_t) trace];
    const double binHz = s.sampleRate / s.fftSize;
    const double b0 = f0 / binHz, b1 = f1 / binHz;
    const int maxBin = s.numBins - 1;

    if (b1 - b0 >= 1.0)
    {
        // Several bins per pixel: take the maximum.
        float m = dsp::kSilenceDb;
        for (int b = juce::jmax (1, (int) std::ceil (b0)); b <= juce::jmin (maxBin, (int) std::floor (b1)); ++b)
            m = juce::jmax (m, v[(size_t) b]);
        return m;
    }
    // Less than a bin per pixel: interpolate (in dB) for a smooth curve.
    const double c = 0.5 * (b0 + b1);
    const int i = juce::jlimit (0, maxBin - 1, (int) c);
    const float t = (float) (c - i);
    return v[(size_t) i] + t * (v[(size_t) i + 1] - v[(size_t) i]);
}

void SpectrumView::paint (juce::Graphics& g)
{
    const auto& s = ctx.engine.getSpectrum();
    minDb = ctx.param (ids::rtaMin);
    maxDb = juce::jmax (minDb + 10.0f, ctx.param (ids::rtaMax));
    const float labelH = ui().textPx (12.5f);

    g.setColour (colours::track);
    g.fillRoundedRectangle (plot, ui().px (3.0f));

    // ---- grid -----------------------------------------------------------------
    g.setFont (font (labelH));
    for (double decade = 10.0; decade <= 10000.0; decade *= 10.0)
        for (int k = 1; k <= 9; ++k)
        {
            const double f = decade * k;
            if (f < kFMin || f > kFMax) continue;
            g.setColour (k == 1 ? colours::slateLight.withAlpha (0.8f) : colours::grid.withAlpha (0.7f));
            g.drawVerticalLine (juce::roundToInt (freqToX (f)), plot.getY(), plot.getBottom());
        }
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        g.setColour (colours::textDim);
        const auto txt = f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f);
        g.drawText (txt, juce::Rectangle<float> (freqToX (f) - 25, plot.getBottom() + 2, 50, labelH * 1.4f), juce::Justification::centred);
    }
    // Pick the smallest "nice" step whose labels don't overlap.
    float dbStep = 60.0f;
    for (float candidate : { 6.0f, 10.0f, 12.0f, 20.0f, 30.0f })
        if (plot.getHeight() * candidate / (maxDb - minDb) >= labelH * 1.6f) { dbStep = candidate; break; }
    for (float db = std::ceil (minDb / dbStep) * dbStep; db <= maxDb + 0.01f; db += dbStep)
    {
        const float y = dbToY (db);
        g.setColour (colours::grid);
        g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
        g.setColour (colours::textDim);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (0, y - labelH, plot.getX() - ui().px (4.0f), labelH * 2), juce::Justification::centredRight);
    }

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (plot.toNearestInt());

    // ---- RTA bars -------------------------------------------------------------
    const float gap = juce::jmax (1.0f, ui().px (2.0f));
    for (int b = 0; b < dsp::kNumRtaBands; ++b)
    {
        if (! s.rtaActive[(size_t) b]) continue;
        const double fc = dsp::ThirdOctaveBank::centreFrequency (b);
        const float x0 = freqToX (fc * std::pow (2.0, -1.0 / 6.0)) + gap * 0.5f;
        const float x1 = freqToX (fc * std::pow (2.0, 1.0 / 6.0)) - gap * 0.5f;
        const float y = dbToY (s.rtaDb[(size_t) b]);
        auto bar = juce::Rectangle<float> (x0, y, x1 - x0, plot.getBottom() - y);

        g.setGradientFill (juce::ColourGradient (colours::fill.withAlpha (0.65f), 0, plot.getY(),
                                                 colours::fillDim.withAlpha (0.35f), 0, plot.getBottom(), false));
        g.fillRect (bar);
        if (b == selectedBand)
        {
            g.setColour (colours::accent);
            g.drawRect (bar.withTop (plot.getY()), juce::jmax (1.0f, ui().px (1.5f)));
        }

        const float yh = dbToY (s.rtaHoldDb[(size_t) b]);
        g.setColour (s.rtaHoldDb[(size_t) b] > maxDb - 0.5f ? colours::over : colours::fill);
        g.fillRect (juce::Rectangle<float> (x0, yh - ui().px (1.0f), x1 - x0, juce::jmax (1.5f, ui().px (2.5f))));
    }

    // ---- FFT curve(s) ---------------------------------------------------------
    if (ctx.paramBool (ids::fftShow) && s.numBins > 0)
    {
        const float step = juce::jmax (1.0f, ui().px (1.5f));
        auto buildPath = [&] (int trace)
        {
            juce::Path p;
            bool started = false;
            for (float x = plot.getX(); x <= plot.getRight(); x += step)
            {
                const double f0 = xToFreq (x - step * 0.5f), f1 = xToFreq (x + step * 0.5f);
                const float db = traceValueAt (trace, f0, f1, s) + slopeAt (0.5 * (f0 + f1));
                const float y = dbToY (db);
                if (! started) { p.startNewSubPath (x, y); started = true; }
                else p.lineTo (x, y);
            }
            return p;
        };

        const juce::Colour traceColours[] = { colours::signal, colours::fill };
        for (int t = s.numTraces - 1; t >= 0; --t)
        {
            auto line = buildPath (t);
            auto fill = line;
            fill.lineTo (plot.getRight(), plot.getBottom());
            fill.lineTo (plot.getX(), plot.getBottom());
            fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (traceColours[t].withAlpha (0.22f), 0, plot.getY(),
                                                     traceColours[t].withAlpha (0.02f), 0, plot.getBottom(), false));
            g.fillPath (fill);
            g.setColour (traceColours[t]);
            g.strokePath (line, juce::PathStrokeType (juce::jmax (1.2f, ui().px (1.8f)), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        if (ctx.paramBool (ids::fftPeak))
        {
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.strokePath (buildPath (-1), juce::PathStrokeType (juce::jmax (1.0f, ui().px (1.0f))));
        }

        if (s.numTraces == 2)
        {
            g.setFont (font (labelH, true));
            g.setColour (colours::signal);
            g.drawText ("L", plot.reduced (ui().px (8.0f)).removeFromTop (labelH * 1.3f), juce::Justification::topRight);
            g.setColour (colours::fill);
            g.drawText ("R    ", plot.reduced (ui().px (8.0f)).removeFromTop (labelH * 1.3f), juce::Justification::topRight);
        }
    }

    // ---- selected band read-out ------------------------------------------------
    if (selectedBand >= 0)
    {
        const auto b = (size_t) selectedBand;
        const juce::String text = juce::String (dsp::ThirdOctaveBank::nominalLabel (selectedBand)) + " Hz   now "
                                + formatDb (s.rtaDb[b]) + " dB   max " + formatDb (s.rtaMaxDb[b]) + " dB";
        const float h = ui().readoutPx (22.0f);
        const float w = juce::GlyphArrangement::getStringWidth (font (h * 0.75f, true), text) + h;
        const float cx = juce::jlimit (plot.getX() + w * 0.5f, plot.getRight() - w * 0.5f, freqToX (dsp::ThirdOctaveBank::centreFrequency (selectedBand)));
        auto box = juce::Rectangle<float> (w, h).withCentre ({ cx, plot.getY() + h });
        g.setColour (colours::panelHeader.withAlpha (0.92f));
        g.fillRoundedRectangle (box, ui().px (4.0f));
        g.setColour (colours::accent);
        g.drawRoundedRectangle (box, ui().px (4.0f), 1.0f);
        g.setColour (colours::text);
        g.setFont (font (h * 0.75f, true));
        g.drawText (text, box, juce::Justification::centred);
    }

    // ---- hover read-out ------------------------------------------------------
    if (plot.contains (hover) && s.numBins > 0)
    {
        g.setColour (colours::text.withAlpha (0.35f));
        g.drawVerticalLine (juce::roundToInt (hover.x), plot.getY(), plot.getBottom());
        const double f = xToFreq (hover.x);
        const float db = traceValueAt (0, f * 0.995, f * 1.005, s) + slopeAt (f);
        const juce::String text = formatFrequency (f) + "   " + formatDb (db) + " dB   " + noteName (f);
        const float h = ui().textPx (20.0f);
        const float w = juce::GlyphArrangement::getStringWidth (font (h * 0.72f, true), text) + h;
        auto box = juce::Rectangle<float> (w, h).withPosition (hover.x + ui().px (12.0f), hover.y - h - ui().px (6.0f));
        if (box.getRight() > plot.getRight()) box.setX (hover.x - w - ui().px (12.0f));
        if (box.getY() < plot.getY()) box.setY (hover.y + ui().px (12.0f));
        g.setColour (colours::background.withAlpha (0.85f));
        g.fillRoundedRectangle (box, ui().px (3.0f));
        g.setColour (colours::text);
        g.setFont (font (h * 0.72f, true));
        g.drawText (text, box, juce::Justification::centred);
    }
}

void SpectrumView::mouseMove (const juce::MouseEvent& e)  { hover = e.position; }
void SpectrumView::mouseExit (const juce::MouseEvent&)    { hover = { -1, -1 }; }

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    if (! plot.contains (e.position))
        return;
    const double f = xToFreq (e.position.x);
    const int band = juce::jlimit (0, dsp::kNumRtaBands - 1, (int) std::lround (10.0 * std::log10 (f / 1000.0)) + 17);
    selectedBand = band == selectedBand ? -1 : band;
}
} // namespace lumetra::ui
