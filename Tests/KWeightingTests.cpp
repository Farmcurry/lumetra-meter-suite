/*
    K-weighting filter tests.
      - 48 kHz coefficients must match the table in ITU-R BS.1770-4 (Tables 1 & 2).
      - A 0 dBFS 997 Hz sine in one channel must read -3.01 LUFS (BS.1770 calibration).
      - The response must be consistent at other sample rates.
*/
#include "TestSignals.h"
#include "DSP/KWeighting.h"

using namespace lumetra;

class KWeightingTests : public juce::UnitTest
{
public:
    KWeightingTests() : juce::UnitTest ("K-weighting filter", "Lumetra DSP") {}

    void runTest() override
    {
        beginTest ("48 kHz coefficients match BS.1770-4 tables");
        {
            const auto s1 = dsp::KWeightingFilter::shelvingStage (48000.0);
            expectWithinAbsoluteError (s1.b0,  1.53512485958697, 1e-8);
            expectWithinAbsoluteError (s1.b1, -2.69169618940638, 1e-8);
            expectWithinAbsoluteError (s1.b2,  1.19839281085285, 1e-8);
            expectWithinAbsoluteError (s1.a1, -1.69065929318241, 1e-8);
            expectWithinAbsoluteError (s1.a2,  0.73248077421585, 1e-8);

            const auto s2 = dsp::KWeightingFilter::highPassStage (48000.0);
            expectEquals (s2.b0, 1.0);
            expectEquals (s2.b1, -2.0);
            expectEquals (s2.b2, 1.0);
            expectWithinAbsoluteError (s2.a1, -1.99004745483398, 1e-8);
            expectWithinAbsoluteError (s2.a2,  0.99007225036621, 1e-8);
        }

        beginTest ("Frequency response shape");
        {
            // ~ +4 dB shelf at high frequencies, strong attenuation at very low frequencies.
            expectWithinAbsoluteError (dsp::KWeightingFilter::responseDb (10000.0, 48000.0), 4.0, 0.25);
            expectLessThan (dsp::KWeightingFilter::responseDb (20.0, 48000.0), -10.0);
            // Same analog prototype -> nearly the same response at 44.1 and 96 kHz
            // (the bilinear transform warps slightly differently: a few hundredths of a dB).
            for (double f : { 100.0, 1000.0, 5000.0 })
            {
                const double r48 = dsp::KWeightingFilter::responseDb (f, 48000.0);
                expectWithinAbsoluteError (dsp::KWeightingFilter::responseDb (f, 44100.0), r48, 0.05);
                expectWithinAbsoluteError (dsp::KWeightingFilter::responseDb (f, 96000.0), r48, 0.05);
            }
        }

        beginTest ("Calibration: 0 dBFS 997 Hz sine in one channel reads -3.01 LUFS");
        for (double fs : { 44100.0, 48000.0, 96000.0 })
        {
            test::MeterRun run (fs, { 1.0f });
            run.play ({ { 0.0 }, 10.0 }, 997.0);
            expectWithinAbsoluteError (run.meter.getIntegrated(), -3.01, 0.05);
        }
    }
};

static KWeightingTests kWeightingTests;
