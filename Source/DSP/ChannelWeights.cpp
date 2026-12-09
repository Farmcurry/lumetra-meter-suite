#include "ChannelWeights.h"

namespace lumetra::dsp
{
std::vector<float> loudnessWeightsForLayout (const juce::AudioChannelSet& layout, int numChannels)
{
    std::vector<float> w ((size_t) juce::jmax (1, numChannels), 1.0f);

    if (layout.size() != numChannels || layout.isDiscreteLayout())
        return w; // unknown mapping: weight everything equally

    using CT = juce::AudioChannelSet::ChannelType;

    for (int i = 0; i < numChannels; ++i)
    {
        const auto t = layout.getTypeOfChannel (i);

        if (t == CT::LFE || t == CT::LFE2)
            w[(size_t) i] = 0.0f;
        else if (t == CT::leftSurround || t == CT::rightSurround
              || t == CT::leftSurroundSide || t == CT::rightSurroundSide
              || t == CT::leftSurroundRear || t == CT::rightSurroundRear
              || t == CT::centreSurround)
            w[(size_t) i] = 1.41f;
        else
            w[(size_t) i] = 1.0f;
    }
    return w;
}

juce::String describeLayout (const juce::AudioChannelSet& layout, int numChannels)
{
    if (numChannels == 1) return "Mono";
    if (numChannels == 2) return "Stereo";

    if (layout.size() == numChannels && ! layout.isDiscreteLayout())
    {
        auto name = layout.getDescription();
        if (name.isNotEmpty())
            return name;
    }
    return juce::String (numChannels) + " ch";
}
} // namespace lumetra::dsp
