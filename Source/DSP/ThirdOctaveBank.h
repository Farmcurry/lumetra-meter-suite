#pragma once
/*
    ThirdOctaveBank.h
    -----------------
    31-band 1/3-octave real-time analyser (20 Hz .. 20 kHz, base-10 centres
    fc = 1000 * 10^(n/10)). Each band is two cascaded RBJ band-pass biquads
    (4th order, Q chosen so the cascade's -3 dB bandwidth is one third octave),
    followed by mean-square integration with the selected averaging time.

    Using an IIR bank (instead of summing FFT bins) keeps the low bands accurate
    for every FFT size. Runs on the analysis thread only.
*/
#include "Biquad.h"
#include <array>

namespace lumetra::dsp
{
class ThirdOctaveBank
{
public:
    static constexpr int numBands = 31;
    enum class Averaging { realTime = 0, fast, slow, infinite };

    static double centreFrequency (int band) noexcept;
    static const char* nominalLabel (int band) noexcept;

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setAveraging (Averaging a) noexcept;

    /** Feeds a mono analysis signal. */
    void process (const float* data, int numSamples) noexcept;

    /** Sine-calibrated band level in dB (a full-scale sine at fc reads 0 dB). */
    float getBandLevelDb (int band) const noexcept;
    bool isBandActive (int band) const noexcept { return active[(size_t) band]; }

private:
    double sampleRate = 48000.0;
    Averaging averaging = Averaging::fast;
    double smoothingCoeff = 0.0;

    std::array<Biquad, numBands> stageA, stageB;
    std::array<double, numBands> meanSquare {}, sum {};
    std::array<bool, numBands> active {};
    double count = 0.0;
};
} // namespace lumetra::dsp
