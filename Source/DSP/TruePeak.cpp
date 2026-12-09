#include "TruePeak.h"
#include <algorithm>
#include <cmath>

namespace lumetra::dsp
{
// ITU-R BS.1770-4, Annex 2, Table: 48-tap interpolating FIR, split into 4 phases.
const float TruePeakDetector::coefficients[numPhases][tapsPerPhase] =
{
    {  0.0017089843750f,  0.0109863281250f, -0.0196533203125f,  0.0332031250000f,
      -0.0594482421875f,  0.1373291015625f,  0.9721679687500f, -0.1022949218750f,
       0.0476074218750f, -0.0266113281250f,  0.0148925781250f, -0.0083007812500f },
    { -0.0291748046875f,  0.0292968750000f, -0.0517578125000f,  0.0891113281250f,
      -0.1665039062500f,  0.4650878906250f,  0.7797851562500f, -0.2003173828125f,
       0.1015625000000f, -0.0582275390625f,  0.0330810546875f, -0.0189208984375f },
    { -0.0189208984375f,  0.0330810546875f, -0.0582275390625f,  0.1015625000000f,
      -0.2003173828125f,  0.7797851562500f,  0.4650878906250f, -0.1665039062500f,
       0.0891113281250f, -0.0517578125000f,  0.0292968750000f, -0.0291748046875f },
    { -0.0083007812500f,  0.0148925781250f, -0.0266113281250f,  0.0476074218750f,
      -0.1022949218750f,  0.9721679687500f,  0.1373291015625f, -0.0594482421875f,
       0.0332031250000f, -0.0196533203125f,  0.0109863281250f,  0.0017089843750f }
};

void TruePeakDetector::prepare (int numChannels)
{
    states.assign ((size_t) std::max (1, numChannels), {});
}

void TruePeakDetector::reset() noexcept
{
    for (auto& s : states)
    {
        s.history.fill (0.0f);
        s.pos = 0;
    }
}

float TruePeakDetector::processBlock (int channel, const float* data, int numSamples) noexcept
{
    if (channel < 0 || channel >= (int) states.size())
        return 0.0f;

    auto& s = states[(size_t) channel];
    float peak = 0.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        const float x = data[n];
        s.history[(size_t) s.pos] = x;
        s.history[(size_t) (s.pos + tapsPerPhase)] = x;

        // newest sample is at history[pos + 12], x[n-k] = history[pos + 12 - k]
        const float* newest = s.history.data() + s.pos + tapsPerPhase;

        for (int p = 0; p < numPhases; ++p)
        {
            const float* h = coefficients[p];
            float y = 0.0f;
            for (int k = 0; k < tapsPerPhase; ++k)
                y += h[k] * newest[-k];
            peak = std::max (peak, std::abs (y));
        }

        peak = std::max (peak, std::abs (x));
        s.pos = (s.pos + 1) % tapsPerPhase;
    }

    return peak;
}

float TruePeakDetector::measure (const float* data, int numSamples)
{
    TruePeakDetector d;
    d.prepare (1);
    float p = d.processBlock (0, data, numSamples);
    // Flush the filter so the last input samples are fully interpolated.
    const float zeros[TruePeakDetector::tapsPerPhase] = {};
    p = std::max (p, d.processBlock (0, zeros, TruePeakDetector::tapsPerPhase));
    return p;
}
} // namespace lumetra::dsp
