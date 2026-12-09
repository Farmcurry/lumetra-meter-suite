/*
    Gating / integration tests with the EBU Tech 3341 (loudness) and
    Tech 3342 (loudness range) minimum-requirement test signals.
    All signals are 1 kHz sines; levels are dBFS sine peak per channel.
    Tolerances are those of the EBU documents (+-0.1 LU for I/M/S, +-1 LU for LRA).
*/
#include "TestSignals.h"
#include "DSP/ChannelWeights.h"

using namespace lumetra;
using test::stereo;

class GatingTests : public juce::UnitTest
{
public:
    GatingTests() : juce::UnitTest ("BS.1770 gating (EBU Tech 3341/3342)", "Lumetra DSP") {}

    void runTest() override
    {
        for (double fs : { 48000.0, 44100.0 })
        {
            const juce::String rate = " @ " + juce::String (fs / 1000.0) + " kHz";

            beginTest ("Tech 3341 case 1: stereo -23 dBFS, 20 s" + rate);
            {
                test::MeterRun r (fs, test::stereoWeights());
                r.play (stereo (-23.0, 20.0));
                expectWithinAbsoluteError (r.meter.getMomentary(), -23.0, 0.1);
                expectWithinAbsoluteError (r.meter.getShortTerm(), -23.0, 0.1);
                expectWithinAbsoluteError (r.meter.getIntegrated(), -23.0, 0.1);
            }

            beginTest ("Tech 3341 case 2: stereo -33 dBFS, 20 s" + rate);
            {
                test::MeterRun r (fs, test::stereoWeights());
                r.play (stereo (-33.0, 20.0));
                expectWithinAbsoluteError (r.meter.getMomentary(), -33.0, 0.1);
                expectWithinAbsoluteError (r.meter.getShortTerm(), -33.0, 0.1);
                expectWithinAbsoluteError (r.meter.getIntegrated(), -33.0, 0.1);
            }

            beginTest ("Tech 3341 case 3: relative gate (-36/-23/-36)" + rate);
            {
                test::MeterRun r (fs, test::stereoWeights());
                r.play (stereo (-36.0, 10.0));
                r.play (stereo (-23.0, 60.0));
                r.play (stereo (-36.0, 10.0));
                expectWithinAbsoluteError (r.meter.getIntegrated(), -23.0, 0.1);
            }

            beginTest ("Tech 3341 case 4: absolute + relative gate (-72/-36/-23/-36/-72)" + rate);
            {
                test::MeterRun r (fs, test::stereoWeights());
                r.play (stereo (-72.0, 10.0));
                r.play (stereo (-36.0, 10.0));
                r.play (stereo (-23.0, 60.0));
                r.play (stereo (-36.0, 10.0));
                r.play (stereo (-72.0, 10.0));
                expectWithinAbsoluteError (r.meter.getIntegrated(), -23.0, 0.1);
            }

            beginTest ("Tech 3341 case 5: -26/-20/-26 dBFS (20 s / 20.1 s / 20 s)" + rate);
            {
                test::MeterRun r (fs, test::stereoWeights());
                r.play (stereo (-26.0, 20.0));
                r.play (stereo (-20.0, 20.1));
                r.play (stereo (-26.0, 20.0));
                expectWithinAbsoluteError (r.meter.getIntegrated(), -23.0, 0.1);
            }

            beginTest ("Tech 3341 case 6: 5.0 channels (L/R -28, C -24, Ls/Rs -30)" + rate);
            {
                const auto layout = juce::AudioChannelSet::create5point0();
                const auto weights = dsp::loudnessWeightsForLayout (layout, layout.size());

                // Build per-channel levels in the layout's channel order.
                std::vector<double> levels;
                for (int i = 0; i < layout.size(); ++i)
                {
                    using CT = juce::AudioChannelSet::ChannelType;
                    const auto t = layout.getTypeOfChannel (i);
                    levels.push_back (t == CT::centre ? -24.0
                                    : (t == CT::left || t == CT::right) ? -28.0 : -30.0);
                }

                test::MeterRun r (fs, weights);
                r.play ({ levels, 20.0 });
                expectWithinAbsoluteError (r.meter.getIntegrated(), -23.0, 0.1);
            }
        }

        beginTest ("Silence only: integrated is -inf (absolute gate)");
        {
            test::MeterRun r (48000.0, test::stereoWeights());
            r.play (stereo (-300.0, 5.0));
            expect (std::isinf (r.meter.getIntegrated()) && r.meter.getIntegrated() < 0);
            r.play (stereo (-75.0, 5.0)); // below -70 LUFS: still gated out
            expect (std::isinf (r.meter.getIntegrated()));
        }

        beginTest ("Integration pause excludes audio from the measurement");
        {
            test::MeterRun r (48000.0, test::stereoWeights());
            r.play (stereo (-23.0, 10.0));
            r.meter.setIntegrationEnabled (false);
            r.play (stereo (-10.0, 10.0));      // ignored for I, but M follows the signal
            expectWithinAbsoluteError (r.meter.getMomentary(), -10.0, 0.1);
            r.meter.setIntegrationEnabled (true);
            r.play (stereo (-23.0, 1.0));
            expectWithinAbsoluteError (r.meter.getIntegrated(), -23.0, 0.1);
        }

        beginTest ("Momentary / short-term maxima");
        {
            test::MeterRun r (48000.0, test::stereoWeights());
            r.play (stereo (-30.0, 5.0));
            r.play (stereo (-18.0, 4.0));
            r.play (stereo (-30.0, 5.0));
            expectWithinAbsoluteError (r.meter.getMomentaryMax(), -18.0, 0.1);
            expectWithinAbsoluteError (r.meter.getShortTermMax(), -18.0, 0.1);
        }

        // ---- EBU Tech 3342 loudness range --------------------------------------
        struct LraCase { const char* name; std::vector<std::pair<double, double>> segs; double expected; };
        const LraCase lraCases[] =
        {
            { "Tech 3342 case 1: -20/-30 dBFS, 20 s each",       { { -20, 20 }, { -30, 20 } },                         10.0 },
            { "Tech 3342 case 2: -20/-15 dBFS, 20 s each",       { { -20, 20 }, { -15, 20 } },                          5.0 },
            { "Tech 3342 case 3: -40/-20 dBFS, 20 s each",       { { -40, 20 }, { -20, 20 } },                         20.0 },
            { "Tech 3342 case 4: -50/-35/-20/-35/-50 dBFS",      { { -50, 20 }, { -35, 20 }, { -20, 20 }, { -35, 20 }, { -50, 20 } }, 15.0 },
        };

        for (const auto& c : lraCases)
        {
            beginTest (c.name);
            test::MeterRun r (48000.0, test::stereoWeights());
            for (auto& [db, sec] : c.segs)
                r.play (stereo (db, sec));
            expectWithinAbsoluteError (r.meter.getLoudnessRange(), c.expected, 1.0);
        }
    }
};

static GatingTests gatingTests;
