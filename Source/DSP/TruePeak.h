#pragma once
/*
    TruePeak.h
    ----------
    ITU-R BS.1770-4 Annex 2 true-peak estimation: 4x oversampling with the
    48-tap polyphase FIR given in the recommendation (4 phases x 12 taps),
    then the absolute maximum of all interpolated samples.

    The original sample is included in the maximum, so the reading never falls
    below the sample peak (the reference filter can under-read by a few
    hundredths of a dB on isolated samples).

    No allocation after prepare(); one instance handles all channels.
*/
#include <array>
#include <vector>

namespace lumetra::dsp
{
class TruePeakDetector
{
public:
    static constexpr int numPhases = 4;
    static constexpr int tapsPerPhase = 12;
    static const float coefficients[numPhases][tapsPerPhase];

    void prepare (int numChannels);
    void reset() noexcept;

    /** Returns the maximum absolute (linear) true-peak value found in this block. */
    float processBlock (int channel, const float* data, int numSamples) noexcept;

    /** Convenience for tests: true peak (linear) of a whole mono signal. */
    static float measure (const float* data, int numSamples);

private:
    struct ChannelState
    {
        std::array<float, 2 * tapsPerPhase> history {}; // duplicated ring for contiguous reads
        int pos = 0;
    };
    std::vector<ChannelState> states;
};
} // namespace lumetra::dsp
