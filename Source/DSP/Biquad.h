#pragma once
/*
    Biquad.h
    --------
    Minimal double-precision biquad (transposed direct form II).
    Used by the K-weighting filter, the speech detector and the 1/3-octave bank.
    Header-only, no allocation, safe on any thread.
*/
#include <cmath>

namespace lumetra::dsp
{
/** Normalised biquad coefficients (a0 == 1). */
struct BiquadCoeffs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

struct Biquad
{
    BiquadCoeffs c;
    double z1 = 0.0, z2 = 0.0;

    inline double process (double x) noexcept
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0.0; }

    /** Magnitude response |H(e^jw)| at frequency f (Hz) for sample rate fs. */
    static double magnitude (const BiquadCoeffs& k, double f, double fs) noexcept
    {
        const double w = 2.0 * 3.14159265358979323846 * f / fs;
        const double cr = std::cos (w), ci = -std::sin (w);       // z^-1
        const double c2r = std::cos (2 * w), c2i = -std::sin (2 * w); // z^-2
        const double nr = k.b0 + k.b1 * cr + k.b2 * c2r, ni = k.b1 * ci + k.b2 * c2i;
        const double dr = 1.0 + k.a1 * cr + k.a2 * c2r,  di = k.a1 * ci + k.a2 * c2i;
        return std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
    }

    //== RBJ cookbook designs ===================================================
    static BiquadCoeffs bandPass (double fc, double q, double fs) noexcept
    {
        const double w0 = 2.0 * 3.14159265358979323846 * fc / fs;
        const double alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        return { alpha / a0, 0.0, -alpha / a0, -2.0 * std::cos (w0) / a0, (1.0 - alpha) / a0 };
    }

    static BiquadCoeffs highPass (double fc, double q, double fs) noexcept
    {
        const double w0 = 2.0 * 3.14159265358979323846 * fc / fs;
        const double alpha = std::sin (w0) / (2.0 * q), cw = std::cos (w0);
        const double a0 = 1.0 + alpha;
        return { (1.0 + cw) / 2.0 / a0, -(1.0 + cw) / a0, (1.0 + cw) / 2.0 / a0, -2.0 * cw / a0, (1.0 - alpha) / a0 };
    }

    static BiquadCoeffs lowPass (double fc, double q, double fs) noexcept
    {
        const double w0 = 2.0 * 3.14159265358979323846 * fc / fs;
        const double alpha = std::sin (w0) / (2.0 * q), cw = std::cos (w0);
        const double a0 = 1.0 + alpha;
        return { (1.0 - cw) / 2.0 / a0, (1.0 - cw) / a0, (1.0 - cw) / 2.0 / a0, -2.0 * cw / a0, (1.0 - alpha) / a0 };
    }
};
} // namespace lumetra::dsp
