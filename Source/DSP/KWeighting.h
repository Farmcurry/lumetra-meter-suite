#pragma once
/*
    KWeighting.h
    ------------
    ITU-R BS.1770-4 K-weighting pre-filter: a high-frequency shelving stage
    ("head" model, +4 dB above ~1.5 kHz) followed by the RLB high-pass stage.

    The standard publishes coefficients for 48 kHz only. For any other rate we
    re-derive the coefficients from the analog prototype parameters (the same
    approach as most reference implementations), which reproduces the 48 kHz
    table to ~1e-10 and keeps the response correct at 44.1/88.2/96/192 kHz.
*/
#include "Biquad.h"

namespace lumetra::dsp
{
class KWeightingFilter
{
public:
    /** Stage 1: high shelf (+4 dB, f0 ~ 1681.97 Hz). */
    static BiquadCoeffs shelvingStage (double sampleRate) noexcept;
    /** Stage 2: RLB high pass (f0 ~ 38.14 Hz). b = {1, -2, 1}. */
    static BiquadCoeffs highPassStage (double sampleRate) noexcept;
    /** Combined magnitude response in dB (used by tests and documentation). */
    static double responseDb (double frequency, double sampleRate) noexcept;

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    inline double process (double x) noexcept { return stage2.process (stage1.process (x)); }

private:
    Biquad stage1, stage2;
};
} // namespace lumetra::dsp
