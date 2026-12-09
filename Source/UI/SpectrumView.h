#pragma once
/*
    SpectrumView.h
    --------------
    31-band 1/3-octave RTA bars with peak-hold markers, overlaid with a smooth
    FFT spectrum curve (filled line) and optional peak-hold trace.

      * log frequency axis 20 Hz .. 20 kHz, dB axis from the RTA min/max settings;
      * slope 0 / 3 / 4.5 dB per octave (pivot 1 kHz) applied to the FFT curve;
      * Stereo channel mode draws L and R curves;
      * click a band: shows its "now" and "max" levels (click again to clear);
      * hover: frequency, level and nearest musical note (+cents).
*/
#include "ViewContext.h"

namespace lumetra::ui
{
class SpectrumView : public MeterView
{
public:
    explicit SpectrumView (ViewContext& c) : MeterView (c) { setRepaintsOnMouseActivity (false); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

    /** "A4 +0c" style note name for a frequency (shared with the spectrogram). */
    static juce::String noteName (double frequency);
    static juce::String formatFrequency (double frequency);

private:
    float freqToX (double f) const noexcept;
    double xToFreq (float x) const noexcept;
    float dbToY (float db) const noexcept;
    float traceValueAt (int trace, double f0, double f1, const dsp::SpectrumSnapshot&) const noexcept;
    float slopeAt (double f) const noexcept;

    juce::Rectangle<float> plot;
    float minDb = -90.0f, maxDb = 0.0f;
    int selectedBand = -1;
    juce::Point<float> hover { -1, -1 };
};
} // namespace lumetra::ui
