#include "SpectrumAnalyzer.h"
#include <cmath>

namespace lumetra::dsp
{
SpectrumAnalyzer::SpectrumAnalyzer()
    : ringL ((size_t) maxSize, 0.0f), ringR ((size_t) maxSize, 0.0f), work ((size_t) (2 * maxSize), 0.0f)
{
    constexpr double twoPi = 6.283185307179586;

    for (int o = 0; o < numOrders; ++o)
    {
        const int n = 1 << (o + minOrder);
        ffts[(size_t) o] = std::make_unique<juce::dsp::FFT> (o + minOrder);

        auto& hann = windows[(size_t) o][0];
        auto& bh = windows[(size_t) o][1];
        hann.resize ((size_t) n);
        bh.resize ((size_t) n);

        double sumH = 0.0, sumB = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double x = twoPi * i / (double) n; // periodic windows
            const double h = 0.5 - 0.5 * std::cos (x);
            const double b = 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2 * x) - 0.01168 * std::cos (3 * x);
            hann[(size_t) i] = (float) h;
            bh[(size_t) i] = (float) b;
            sumH += h;
            sumB += b;
        }
        windowGain[(size_t) o] = { sumH / 2.0, sumB / 2.0 };
    }
}

void SpectrumAnalyzer::reset() noexcept
{
    std::fill (ringL.begin(), ringL.end(), 0.0f);
    std::fill (ringR.begin(), ringR.end(), 0.0f);
    writePos = 0;
}

void SpectrumAnalyzer::pushSamples (const float* left, const float* right, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
    {
        ringL[(size_t) writePos] = left[i];
        ringR[(size_t) writePos] = right[i];
        writePos = (writePos + 1) & (maxSize - 1);
    }
}

void SpectrumAnalyzer::computePower (Source source, int order, Window window, float* outPower) noexcept
{
    order = juce::jlimit (minOrder, maxOrder, order);
    const int oi = order - minOrder;
    const int n = 1 << order;
    const auto& w = windows[(size_t) oi][(size_t) window];

    // Copy the latest n samples (oldest first), mixed according to `source`, windowed.
    int idx = (writePos - n) & (maxSize - 1);
    for (int i = 0; i < n; ++i)
    {
        const float l = ringL[(size_t) idx], r = ringR[(size_t) idx];
        float s;
        switch (source)
        {
            case Source::left:  s = l; break;
            case Source::right: s = r; break;
            case Source::mid:   s = 0.5f * (l + r); break;
            case Source::side:  s = 0.5f * (l - r); break;
            default:            s = l; break;
        }
        work[(size_t) i] = s * w[(size_t) i];
        idx = (idx + 1) & (maxSize - 1);
    }
    std::fill (work.begin() + n, work.begin() + 2 * n, 0.0f);

    ffts[(size_t) oi]->performRealOnlyForwardTransform (work.data(), true);

    const double g = windowGain[(size_t) oi][(size_t) window];
    const float norm = (float) (1.0 / (g * g));
    for (int k = 0; k <= n / 2; ++k)
    {
        const float re = work[(size_t) (2 * k)], im = work[(size_t) (2 * k + 1)];
        outPower[k] = (re * re + im * im) * norm;
    }
}
} // namespace lumetra::dsp
