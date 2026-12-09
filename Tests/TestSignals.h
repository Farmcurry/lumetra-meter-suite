#pragma once
/*
    TestSignals.h - helpers that synthesise the EBU Tech 3341 / 3342 test signals
    (sine tones at given dBFS levels and durations) and feed them to the meter.
*/
#include "DSP/LoudnessMeter.h"
#include <juce_core/juce_core.h>
#include <vector>
#include <cmath>

namespace lumetra::test
{
/** One segment of a test signal: per-channel level in dBFS (sine peak) and duration. */
struct Segment
{
    std::vector<double> levelsDb; // one entry per channel; <= -200 means silence
    double seconds;
};

/** Streams sine segments (1 kHz unless stated) through a LoudnessMeter in
    irregular block sizes, like a host would. Returns the max momentary/short-term
    readings seen after their windows were filled, for convenience. */
struct MeterRun
{
    dsp::LoudnessMeter meter;
    double sampleRate;
    double phase = 0.0;

    MeterRun (double fs, const std::vector<float>& weights) : sampleRate (fs)
    {
        meter.prepare (fs, weights);
    }

    void play (const Segment& s, double frequency = 1000.0)
    {
        const int numCh = (int) s.levelsDb.size();
        const auto total = (int64_t) std::llround (s.seconds * sampleRate);
        const int blockSizes[] = { 512, 441, 1024, 64, 2048, 333 };
        std::vector<std::vector<float>> buf ((size_t) numCh, std::vector<float> (4096));
        std::vector<const float*> ptrs ((size_t) numCh);

        int64_t done = 0;
        int bi = 0;
        while (done < total)
        {
            const int n = (int) std::min<int64_t> (blockSizes[bi++ % 6], total - done);
            for (int i = 0; i < n; ++i)
            {
                const double v = std::sin (phase);
                phase += 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;
                for (int ch = 0; ch < numCh; ++ch)
                {
                    const double db = s.levelsDb[(size_t) ch];
                    buf[(size_t) ch][(size_t) i] = db <= -200.0 ? 0.0f : (float) (v * std::pow (10.0, db / 20.0));
                }
            }
            for (int ch = 0; ch < numCh; ++ch)
                ptrs[(size_t) ch] = buf[(size_t) ch].data();
            meter.process (ptrs.data(), numCh, n);
            done += n;
        }
    }
};

inline std::vector<float> stereoWeights() { return { 1.0f, 1.0f }; }
inline Segment stereo (double db, double seconds) { return { { db, db }, seconds }; }
} // namespace lumetra::test
