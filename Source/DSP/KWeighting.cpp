#include "KWeighting.h"
#include <cmath>

namespace lumetra::dsp
{
static constexpr double kPi = 3.14159265358979323846;

BiquadCoeffs KWeightingFilter::shelvingStage (double fs) noexcept
{
    // Analog prototype parameters (derived from the BS.1770 48 kHz table).
    const double f0 = 1681.974450955533;
    const double gainDb = 3.999843853973347;
    const double q = 0.7071752369554196;

    const double k  = std::tan (kPi * f0 / fs);
    const double vh = std::pow (10.0, gainDb / 20.0);
    const double vb = std::pow (vh, 0.4996667741545416);
    const double a0 = 1.0 + k / q + k * k;

    BiquadCoeffs c;
    c.b0 = (vh + vb * k / q + k * k) / a0;
    c.b1 = 2.0 * (k * k - vh) / a0;
    c.b2 = (vh - vb * k / q + k * k) / a0;
    c.a1 = 2.0 * (k * k - 1.0) / a0;
    c.a2 = (1.0 - k / q + k * k) / a0;
    return c;
}

BiquadCoeffs KWeightingFilter::highPassStage (double fs) noexcept
{
    const double f0 = 38.13547087602444;
    const double q = 0.5003270373238773;
    const double k = std::tan (kPi * f0 / fs);
    const double a0 = 1.0 + k / q + k * k;

    BiquadCoeffs c;
    c.b0 = 1.0;
    c.b1 = -2.0;
    c.b2 = 1.0;
    c.a1 = 2.0 * (k * k - 1.0) / a0;
    c.a2 = (1.0 - k / q + k * k) / a0;
    return c;
}

double KWeightingFilter::responseDb (double f, double fs) noexcept
{
    const double m = Biquad::magnitude (shelvingStage (fs), f, fs) * Biquad::magnitude (highPassStage (fs), f, fs);
    return 20.0 * std::log10 (m);
}

void KWeightingFilter::prepare (double fs) noexcept
{
    stage1.c = shelvingStage (fs);
    stage2.c = highPassStage (fs);
    reset();
}

void KWeightingFilter::reset() noexcept
{
    stage1.reset();
    stage2.reset();
}
} // namespace lumetra::dsp
