#pragma once
/*
    LoudnessMeter.h
    ---------------
    ITU-R BS.1770-4 / EBU R128 loudness measurement.

      * K-weighting per channel, channel weights G_i (L/R/C = 1.0, surrounds = 1.41, LFE = 0).
      * 100 ms sub-blocks. Momentary = last 4 sub-blocks (400 ms),
        Short-term = last 30 sub-blocks (3 s). Both update every 100 ms (10 Hz),
        which is what EBU Tech 3341 requires.
      * Integrated loudness: 400 ms gating blocks with 75 % overlap (one per sub-block),
        absolute gate -70 LUFS, relative gate -10 LU (BS.1770-4 sec. 2.8).
      * Loudness Range (EBU Tech 3342): short-term values every 100 ms, absolute
        gate -70 LUFS, relative gate -20 LU, LRA = L95 - L10.

    Long-term statistics are kept in fixed-size 0.01 LU histograms that store the
    *exact* sum of block energies per bin (not a representative value), so memory
    is bounded for arbitrarily long programmes and the error vs. an exact block list
    is limited to blocks lying within 0.01 LU of the relative gate.

    Threading: this class is not thread safe; it is driven by the analysis thread.
    prepare() allocates, everything else is allocation free.
*/
#include "KWeighting.h"
#include <vector>
#include <array>
#include <cstdint>
#include <limits>

namespace lumetra::dsp
{
//==============================================================================
/** Histogram of block energies, used for gating (integrated) and for LRA. */
class GatedHistogram
{
public:
    static constexpr double minLufs = -70.0;  // absolute gate
    static constexpr double maxLufs = 30.0;
    static constexpr double binWidth = 0.01;   // LU
    static constexpr int numBins = (int) ((maxLufs - minLufs) / binWidth);

    GatedHistogram();
    void reset() noexcept;

    /** Adds a block with mean-square energy `e` (already channel-weighted).
        Blocks at or below the absolute gate are ignored. */
    void add (double e) noexcept;

    int64_t getCount() const noexcept { return total; }

    /** BS.1770 two-stage gated loudness (relativeGateLU = -10 for integrated loudness). */
    double gatedLoudness (double relativeGateLU) const noexcept;

    /** EBU Tech 3342 loudness range (relative gate -20 LU, 10th..95th percentile). */
    double loudnessRange() const noexcept;

private:
    std::vector<double> energy;
    std::vector<uint32_t> counts;
    double totalEnergy = 0.0;
    int64_t total = 0;
};

//==============================================================================
class LoudnessMeter
{
public:
    static constexpr double negInf = -std::numeric_limits<double>::infinity();

    /** One 100 ms update, reported to the caller so it can build the history graph. */
    struct Step
    {
        float momentary = -100.0f;
        float shortTerm = -100.0f;
        bool integrating = false;
    };

    LoudnessMeter() = default;

    /** channelWeights.size() defines the channel count. Allocates. */
    void prepare (double sampleRate, const std::vector<float>& channelWeights);

    /** Clears integrated, LRA, maxima and the sliding windows. */
    void reset() noexcept;

    /** When disabled (paused / DAW stopped), M and S keep updating but nothing is
        added to the integrated / LRA statistics and the maxima are frozen. */
    void setIntegrationEnabled (bool shouldIntegrate) noexcept
    {
        if (shouldIntegrate && ! integrating)
            subBlocksSinceResume = 0; // windows still contain paused audio
        integrating = shouldIntegrate;
    }

    /** Processes non-interleaved audio. numChannels may be smaller than the
        prepared channel count (missing channels are treated as silent). */
    void process (const float* const* channels, int numChannels, int numSamples) noexcept;

    /** Steps completed during the last process() call. */
    int getNumSteps() const noexcept { return (int) steps.size(); }
    const Step& getStep (int i) const noexcept { return steps[(size_t) i]; }

    double getMomentary() const noexcept       { return momentary; }
    double getShortTerm() const noexcept       { return shortTerm; }
    double getMomentaryMax() const noexcept    { return momentaryMax; }
    double getShortTermMax() const noexcept    { return shortTermMax; }
    double getIntegrated() const noexcept      { return integratedProgram; }
    double getIntegratedDialogue() const noexcept { return integratedDialogue; }
    double getLoudnessRange() const noexcept   { return lra; }
    double getIntegrationSeconds() const noexcept { return integrationSeconds; }

    /** Fraction of gating blocks classified as speech by the dialogue heuristic. */
    double getSpeechRatio() const noexcept
    {
        return programHist.getCount() > 0 ? (double) dialogueHist.getCount() / (double) programHist.getCount() : 0.0;
    }

    static double energyToLufs (double e) noexcept;

private:
    void completeSubBlock() noexcept;

    double sampleRate = 48000.0;
    int numChannels = 0;
    int subBlockLength = 4800;
    int subBlockPos = 0;
    bool integrating = true;

    std::vector<KWeightingFilter> filters;
    std::vector<float> weights;
    std::vector<double> channelAccum; // per channel sum of squares in the current sub-block

    // Ring of the last 30 sub-block energies (mean square, channel weighted)
    static constexpr int ringSize = 30;
    std::array<double, ringSize> subBlocks {};
    int ringWrite = 0;
    int subBlocksSeen = 0;
    int subBlocksSinceResume = 0; // gating blocks must not overlap paused audio

    //== Dialogue heuristic (see .cpp) ==========================================
    Biquad speechHp, speechLp;
    double speechBandAccum = 0.0, fullBandAccum = 0.0;
    std::array<double, 4> speechBandRing {}, fullBandRing {};

    GatedHistogram programHist, dialogueHist, lraHist;

    double momentary = negInf, shortTerm = negInf;
    double momentaryMax = negInf, shortTermMax = negInf;
    double integratedProgram = negInf, integratedDialogue = negInf, lra = 0.0;
    double integrationSeconds = 0.0;

    std::vector<Step> steps;
};
} // namespace lumetra::dsp
