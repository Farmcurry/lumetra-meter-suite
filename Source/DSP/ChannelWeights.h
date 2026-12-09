#pragma once
/*
    ChannelWeights.h
    ----------------
    SURROUND EXTENSION POINT.
    Maps a host channel layout to BS.1770 channel weights (G_i):

        L, R, C and height channels ........ 1.0
        surround / side / rear channels ..... 1.41 (+1.5 dB)
        LFE ................................. 0   (excluded)

    BS.1770-4 only defines weights up to 5.1; for 7.1 and 7.1.4 we follow the
    common practice of treating all non-front, non-LFE ear-level channels as
    surrounds and heights as 1.0. Change this function to adopt BS.1770-5 /
    other conventions — nothing else in the DSP has to change.
*/
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace lumetra::dsp
{
std::vector<float> loudnessWeightsForLayout (const juce::AudioChannelSet& layout, int numChannels);

/** Friendly name for the top bar, e.g. "Stereo", "5.1", "7.1.4". */
juce::String describeLayout (const juce::AudioChannelSet& layout, int numChannels);
} // namespace lumetra::dsp
