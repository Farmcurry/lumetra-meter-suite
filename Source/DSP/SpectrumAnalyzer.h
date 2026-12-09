#pragma once
/*
    SpectrumAnalyzer.h
    ------------------
    FFT engine shared by the spectrum line ("spectrograph") and the spectrogram.

      * Keeps the most recent 32768 samples of L and R in ring buffers.
      * FFT sizes 2^11 .. 2^15, Hann or 4-term Blackman-Harris window.
      * Produces linear power per bin, normalised so a full-scale sine reads 1.0
        (0 dB) regardless of FFT size and window.

    All FFT plans and windows are created in the constructor, so the analysis
    thread never allocates. Not thread safe: analysis thread only.
*/
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <memory>
#include <vector>

namespace lumetra::dsp
{
class SpectrumAnalyzer
{
public:
    static constexpr int minOrder = 11, maxOrder = 15;
    static constexpr int numOrders = maxOrder - minOrder + 1;
    static constexpr int maxSize = 1 << maxOrder;
    static constexpr int maxBins = maxSize / 2 + 1;

    enum class Window { hann = 0, blackmanHarris };
    enum class Source { left = 0, right, mid, side };

    SpectrumAnalyzer();

    void reset() noexcept;
    void pushSamples (const float* left, const float* right, int numSamples) noexcept;

    /** Writes size/2+1 power values for the latest `1 << order` samples. */
    void computePower (Source source, int order, Window window, float* outPower) noexcept;

private:
    std::array<std::unique_ptr<juce::dsp::FFT>, numOrders> ffts;
    std::array<std::array<std::vector<float>, 2>, numOrders> windows; // [order][window type]
    std::array<std::array<double, 2>, numOrders> windowGain {};       // coherent gain (sum / 2)

    std::vector<float> ringL, ringR;
    int writePos = 0;
    std::vector<float> work; // 2 * maxSize, required by juce::dsp::FFT
};
} // namespace lumetra::dsp
