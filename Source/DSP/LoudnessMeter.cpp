#include "LoudnessMeter.h"
#include <algorithm>
#include <cmath>

namespace lumetra::dsp
{
//==============================================================================
//  GatedHistogram
//==============================================================================
GatedHistogram::GatedHistogram()
    : energy ((size_t) numBins, 0.0), counts ((size_t) numBins, 0u)
{
}

void GatedHistogram::reset() noexcept
{
    std::fill (energy.begin(), energy.end(), 0.0);
    std::fill (counts.begin(), counts.end(), 0u);
    totalEnergy = 0.0;
    total = 0;
}

void GatedHistogram::add (double e) noexcept
{
    const double l = LoudnessMeter::energyToLufs (e);
    if (! (l > minLufs)) // BS.1770: blocks must exceed the absolute gate
        return;

    const int bin = std::clamp ((int) ((l - minLufs) / binWidth), 0, numBins - 1);
    energy[(size_t) bin] += e;
    ++counts[(size_t) bin];
    totalEnergy += e;
    ++total;
}

double GatedHistogram::gatedLoudness (double relativeGateLU) const noexcept
{
    if (total == 0)
        return LoudnessMeter::negInf;

    // Stage 2: relative threshold from the mean of all absolute-gated blocks.
    const double gate = LoudnessMeter::energyToLufs (totalEnergy / (double) total) + relativeGateLU;

    double sum = 0.0;
    int64_t n = 0;

    for (int b = 0; b < numBins; ++b)
    {
        const auto c = counts[(size_t) b];
        if (c == 0)
            continue;

        // A bin is 0.01 LU wide; its mean loudness decides on which side of the gate it lies.
        if (LoudnessMeter::energyToLufs (energy[(size_t) b] / c) > gate)
        {
            sum += energy[(size_t) b];
            n += c;
        }
    }

    return n > 0 ? LoudnessMeter::energyToLufs (sum / (double) n) : LoudnessMeter::negInf;
}

double GatedHistogram::loudnessRange() const noexcept
{
    if (total == 0)
        return 0.0;

    const double gate = LoudnessMeter::energyToLufs (totalEnergy / (double) total) - 20.0;

    // Count of values above the relative gate.
    int64_t n = 0;
    int firstBin = numBins;
    for (int b = 0; b < numBins; ++b)
    {
        if (counts[(size_t) b] == 0)
            continue;
        if (LoudnessMeter::energyToLufs (energy[(size_t) b] / counts[(size_t) b]) > gate)
        {
            n += counts[(size_t) b];
            firstBin = std::min (firstBin, b);
        }
    }

    if (n == 0)
        return 0.0;

    // Percentile indices as used by the EBU reference implementation (rounded).
    const auto lowIndex  = (int64_t) ((double) (n - 1) * 0.10 + 0.5);
    const auto highIndex = (int64_t) ((double) (n - 1) * 0.95 + 0.5);

    double lowValue = 0.0, highValue = 0.0;
    bool haveLow = false;
    int64_t cumulative = 0;

    for (int b = firstBin; b < numBins; ++b)
    {
        const auto c = counts[(size_t) b];
        if (c == 0)
            continue;

        const double l = LoudnessMeter::energyToLufs (energy[(size_t) b] / c);
        if (! (l > gate))
            continue;

        cumulative += c;
        if (! haveLow && cumulative > lowIndex)  { lowValue = l; haveLow = true; }
        if (cumulative > highIndex)               { highValue = l; break; }
    }

    return std::max (0.0, highValue - lowValue);
}

//==============================================================================
//  LoudnessMeter
//==============================================================================
double LoudnessMeter::energyToLufs (double e) noexcept
{
    return e > 0.0 ? -0.691 + 10.0 * std::log10 (e) : negInf;
}

void LoudnessMeter::prepare (double fs, const std::vector<float>& channelWeights)
{
    sampleRate = fs;
    numChannels = (int) channelWeights.size();
    weights = channelWeights;
    filters.assign ((size_t) numChannels, {});
    for (auto& f : filters)
        f.prepare (fs);

    channelAccum.assign ((size_t) numChannels, 0.0);
    subBlockLength = std::max (1, (int) std::lround (fs * 0.1));

    // Dialogue heuristic: unweighted speech band 300 Hz .. 3.4 kHz.
    speechHp.c = Biquad::highPass (300.0, 0.7071, fs);
    speechLp.c = Biquad::lowPass (std::min (3400.0, fs * 0.45), 0.7071, fs);

    steps.clear();
    steps.reserve (256);
    reset();
}

void LoudnessMeter::reset() noexcept
{
    for (auto& f : filters)
        f.reset();
    std::fill (channelAccum.begin(), channelAccum.end(), 0.0);
    subBlocks.fill (0.0);
    speechBandRing.fill (0.0);
    fullBandRing.fill (0.0);
    speechHp.reset();
    speechLp.reset();
    speechBandAccum = fullBandAccum = 0.0;
    ringWrite = 0;
    subBlocksSeen = 0;
    subBlocksSinceResume = 0;
    subBlockPos = 0;

    programHist.reset();
    dialogueHist.reset();
    lraHist.reset();

    momentary = shortTerm = momentaryMax = shortTermMax = negInf;
    integratedProgram = integratedDialogue = negInf;
    lra = 0.0;
    integrationSeconds = 0.0;
    steps.clear();
}

void LoudnessMeter::process (const float* const* data, int numInputChannels, int numSamples) noexcept
{
    steps.clear();
    const int chans = std::min (numInputChannels, numChannels);

    int offset = 0;
    while (offset < numSamples)
    {
        // Process up to the next 100 ms boundary, channel by channel (cache friendly).
        const int todo = std::min (numSamples - offset, subBlockLength - subBlockPos);

        for (int ch = 0; ch < chans; ++ch)
        {
            if (weights[(size_t) ch] <= 0.0f)
                continue; // LFE is excluded from BS.1770 loudness

            auto& filter = filters[(size_t) ch];
            const float* x = data[ch] + offset;
            double acc = 0.0;
            for (int i = 0; i < todo; ++i)
            {
                const double y = filter.process ((double) x[i]);
                acc += y * y;
            }
            channelAccum[(size_t) ch] += acc;
        }

        // Dialogue heuristic on the unweighted (L+R)/2 signal.
        if (chans > 0)
        {
            const float* l = data[0] + offset;
            const float* r = (chans > 1 ? data[1] : data[0]) + offset;
            for (int i = 0; i < todo; ++i)
            {
                const double m = 0.5 * ((double) l[i] + (double) r[i]);
                const double b = speechLp.process (speechHp.process (m));
                speechBandAccum += b * b;
                fullBandAccum += m * m;
            }
        }

        subBlockPos += todo;
        offset += todo;

        if (subBlockPos >= subBlockLength)
            completeSubBlock();
    }
}

void LoudnessMeter::completeSubBlock() noexcept
{
    // Channel-weighted mean square of this 100 ms sub-block.
    double e = 0.0;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        e += (double) weights[(size_t) ch] * channelAccum[(size_t) ch];
        channelAccum[(size_t) ch] = 0.0;
    }
    e /= (double) subBlockLength;

    subBlocks[(size_t) ringWrite] = e;
    speechBandRing[(size_t) (subBlocksSeen % 4)] = speechBandAccum;
    fullBandRing[(size_t) (subBlocksSeen % 4)] = fullBandAccum;
    speechBandAccum = fullBandAccum = 0.0;

    ringWrite = (ringWrite + 1) % ringSize;
    ++subBlocksSeen;
    subBlockPos = 0;

    // Sliding windows. Missing sub-blocks at start-up count as silence.
    auto windowEnergy = [this] (int numBlocks)
    {
        double sum = 0.0;
        for (int i = 1; i <= numBlocks; ++i)
            sum += subBlocks[(size_t) ((ringWrite - i + ringSize) % ringSize)];
        return sum / (double) numBlocks;
    };

    const double momentaryEnergy = windowEnergy (4);
    const double shortTermEnergy = windowEnergy (30);
    momentary = energyToLufs (momentaryEnergy);
    shortTerm = energyToLufs (shortTermEnergy);

    if (integrating)
    {
        ++subBlocksSinceResume;

        if (subBlocksSeen >= 4 && subBlocksSinceResume >= 4)
        {
            // Gating block = the momentary window (400 ms, hop 100 ms -> 75 % overlap).
            programHist.add (momentaryEnergy);

            // Dialogue heuristic: a block is "speech-like" when most of its unweighted
            // energy sits in the 300 Hz-3.4 kHz band. This is a simple, documented
            // approximation and NOT a certified dialogue-intelligence detector.
            double sb = 0.0, fb = 0.0;
            for (int i = 0; i < 4; ++i) { sb += speechBandRing[(size_t) i]; fb += fullBandRing[(size_t) i]; }
            if (fb > 0.0 && sb / fb > 0.55)
                dialogueHist.add (momentaryEnergy);

            momentaryMax = std::max (momentaryMax, momentary);
        }

        if (subBlocksSeen >= ringSize && subBlocksSinceResume >= ringSize)
        {
            lraHist.add (shortTermEnergy);
            shortTermMax = std::max (shortTermMax, shortTerm);
        }

        integratedProgram = programHist.gatedLoudness (-10.0);
        integratedDialogue = dialogueHist.gatedLoudness (-10.0);
        lra = lraHist.loudnessRange();
        integrationSeconds += (double) subBlockLength / sampleRate;
    }

    if (steps.size() < steps.capacity())
        steps.push_back ({ (float) std::max (-200.0, momentary), (float) std::max (-200.0, shortTerm), integrating });
}
} // namespace lumetra::dsp
