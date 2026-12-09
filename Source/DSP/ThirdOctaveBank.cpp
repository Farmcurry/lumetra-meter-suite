#include "ThirdOctaveBank.h"
#include <cmath>
#include <algorithm>

namespace lumetra::dsp
{
double ThirdOctaveBank::centreFrequency (int band) noexcept
{
    return 1000.0 * std::pow (10.0, (band - 17) / 10.0); // band 0 = 19.95 Hz, band 30 = 19.95 kHz
}

const char* ThirdOctaveBank::nominalLabel (int band) noexcept
{
    static const char* labels[numBands] =
    {
        "20", "25", "31.5", "40", "50", "63", "80", "100", "125", "160",
        "200", "250", "315", "400", "500", "630", "800", "1k", "1.25k", "1.6k",
        "2k", "2.5k", "3.15k", "4k", "5k", "6.3k", "8k", "10k", "12.5k", "16k", "20k"
    };
    return labels[std::clamp (band, 0, numBands - 1)];
}

void ThirdOctaveBank::prepare (double fs) noexcept
{
    sampleRate = fs;

    // 1/3 octave: Q = 1 / (2^(1/6) - 2^(-1/6)) = 4.318. For two identical cascaded
    // sections the -3 dB points of the cascade are each section's -1.5 dB points,
    // so each section uses Q / sqrt(sqrt(2) - 1).
    const double qBand = 1.0 / (std::pow (2.0, 1.0 / 6.0) - std::pow (2.0, -1.0 / 6.0));
    const double qSection = qBand * std::sqrt (std::sqrt (2.0) - 1.0);

    for (int b = 0; b < numBands; ++b)
    {
        const double fc = centreFrequency (b);
        active[(size_t) b] = fc < 0.47 * fs;
        const auto c = Biquad::bandPass (std::min (fc, 0.47 * fs), qSection, fs);
        stageA[(size_t) b].c = c;
        stageB[(size_t) b].c = c;
    }

    setAveraging (averaging);
    reset();
}

void ThirdOctaveBank::reset() noexcept
{
    for (int b = 0; b < numBands; ++b)
    {
        stageA[(size_t) b].reset();
        stageB[(size_t) b].reset();
    }
    meanSquare.fill (0.0);
    sum.fill (0.0);
    count = 0.0;
}

void ThirdOctaveBank::setAveraging (Averaging a) noexcept
{
    if (a == Averaging::infinite && averaging != Averaging::infinite)
    {
        sum.fill (0.0);
        count = 0.0;
    }
    averaging = a;

    // Integration time constants: Real Time 30 ms, Fast 125 ms, Slow 1 s.
    const double tau = a == Averaging::realTime ? 0.030 : a == Averaging::fast ? 0.125 : 1.0;
    smoothingCoeff = 1.0 - std::exp (-1.0 / (tau * sampleRate));
}

void ThirdOctaveBank::process (const float* data, int numSamples) noexcept
{
    const bool infinite = averaging == Averaging::infinite;

    for (int b = 0; b < numBands; ++b)
    {
        if (! active[(size_t) b])
            continue;

        auto& a = stageA[(size_t) b];
        auto& c = stageB[(size_t) b];
        double ms = meanSquare[(size_t) b];
        double acc = 0.0;
        const double k = smoothingCoeff;

        for (int i = 0; i < numSamples; ++i)
        {
            const double y = c.process (a.process ((double) data[i]));
            const double y2 = y * y;
            ms += k * (y2 - ms);
            acc += y2;
        }

        meanSquare[(size_t) b] = ms;
        if (infinite)
            sum[(size_t) b] += acc;
    }

    if (infinite)
        count += numSamples;
}

float ThirdOctaveBank::getBandLevelDb (int band) const noexcept
{
    if (! active[(size_t) band])
        return -200.0f;

    const double ms = averaging == Averaging::infinite ? (count > 0 ? sum[(size_t) band] / count : 0.0)
                                                       : meanSquare[(size_t) band];
    // x2: sine calibration (RMS of a sine is peak / sqrt 2)
    return ms > 1e-20 ? (float) (10.0 * std::log10 (ms * 2.0)) : -200.0f;
}
} // namespace lumetra::dsp
