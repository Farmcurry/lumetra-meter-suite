#pragma once
/*
    VuBallistics.h
    --------------
    Classic VU meter (IEC 60268-17 / ANSI C16.5) behaviour, modelled as the
    mechanical 2nd-order system of a moving-coil meter driven by the
    full-wave-rectified signal:

        y'' + 2 z w y' + w^2 y = w^2 |x|

    with z = 0.81 and fn = 2.13 Hz. Simulated step response: 99 % of the final
    deflection after ~300 ms with ~1.3 % overshoot (spec: 300 ms, 1-1.5 %).

    The output is scaled by pi/2 so a steady sine reads its peak amplitude; the
    UI converts that to VU with the reference level (default 0 VU = -18 dBFS).
*/
#include <cmath>

namespace lumetra::dsp
{
class VuBallistics
{
public:
    void prepare (double sampleRate) noexcept
    {
        dt = 1.0 / sampleRate;
        omega = 2.0 * 3.14159265358979323846 * 2.13;
        reset();
    }

    void reset() noexcept { y = v = 0.0; }

    /** Processes a block and returns the current deflection (linear, sine-peak calibrated). */
    float process (const float* data, int numSamples) noexcept
    {
        constexpr double zeta = 0.81;
        constexpr double halfPi = 1.57079632679489661923;
        const double w2 = omega * omega, damping = 2.0 * zeta * omega;

        for (int i = 0; i < numSamples; ++i)
        {
            const double x = std::abs ((double) data[i]) * halfPi;
            // semi-implicit Euler: stable and accurate since w << fs
            v += (w2 * (x - y) - damping * v) * dt;
            y += v * dt;
        }
        return (float) std::max (0.0, y);
    }

    float getValue() const noexcept { return (float) std::max (0.0, y); }

private:
    double dt = 1.0 / 48000.0, omega = 13.4;
    double y = 0.0, v = 0.0;
};
} // namespace lumetra::dsp
