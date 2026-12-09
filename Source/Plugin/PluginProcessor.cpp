#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace lumetra
{
LumetraProcessor::LumetraProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "LumetraState", createParameterLayout()),
      engine (ParamRefs (apvts)),
      stateController (apvts, undoManager),
      presetManager (apvts, stateController)
{
    stateController.getLayout(); // make sure the LAYOUT child exists
    if (! apvts.state.hasProperty (layoutIds::presetName))
        apvts.state.setProperty (layoutIds::presetName, "EBU R128 Broadcast", nullptr);
}

LumetraProcessor::~LumetraProcessor()
{
    engine.release();
}

namespace
{
    // Output matrices {LL, LR, RL, RR} for Stereo, Mono, Left only, Right only.
    // Mono uses (L+R)/2 so in-phase (centred) material keeps its level and
    // anything that cancels in mono audibly drops out.
    constexpr float monitorMatrices[4][4] =
    {
        { 1.0f, 0.0f, 0.0f, 1.0f },   // stereo
        { 0.5f, 0.5f, 0.5f, 0.5f },   // mono sum
        { 1.0f, 0.0f, 1.0f, 0.0f },   // left on both speakers
        { 0.0f, 1.0f, 0.0f, 1.0f },   // right on both speakers
    };
} // namespace

void LumetraProcessor::prepareToPlay (double sampleRate, int)
{
    // Allocation is allowed here (not on the audio thread).
    engine.prepare (sampleRate, getChannelLayoutOfBus (true, 0), getTotalNumInputChannels());
    setLatencySamples (0);

    const int mode = isNonRealtime() ? 0 : juce::jlimit (0, 3, monitorMode.load());
    for (size_t k = 0; k < 4; ++k)
    {
        monitorMatrix[k].reset (sampleRate, 0.02);
        monitorMatrix[k].setCurrentAndTargetValue (monitorMatrices[mode][k]);
    }
}

void LumetraProcessor::applyMonitor (juce::AudioBuffer<float>& buffer) noexcept
{
    if (buffer.getNumChannels() < 2 || getTotalNumInputChannels() < 2)
        return; // mono input: nothing to do

    // Offline render (bounce): always stereo, instantly.
    const bool offline = isNonRealtime();
    const int mode = offline ? 0 : juce::jlimit (0, 3, monitorMode.load (std::memory_order_relaxed));

    bool smoothing = false;
    for (size_t k = 0; k < 4; ++k)
    {
        if (offline) monitorMatrix[k].setCurrentAndTargetValue (monitorMatrices[mode][k]);
        else         monitorMatrix[k].setTargetValue (monitorMatrices[mode][k]);
        smoothing = smoothing || monitorMatrix[k].isSmoothing();
    }

    if (mode == 0 && ! smoothing)
        return; // stereo: leave the audio bit-exact

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float ll = monitorMatrix[0].getNextValue(), lr = monitorMatrix[1].getNextValue();
        const float rl = monitorMatrix[2].getNextValue(), rr = monitorMatrix[3].getNextValue();
        const float inL = l[i], inR = r[i];
        l[i] = ll * inL + lr * inR;
        r[i] = rl * inL + rr * inR;
    }
}

void LumetraProcessor::releaseResources()
{
    engine.release();
}

bool LumetraProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    // Pass-through meter: output must match input. Mono .. 7.1.4 (12 channels).
    if (in != out || in.isDisabled())
        return false;
    return in.size() >= 1 && in.size() <= dsp::kMaxChannels;
}

void LumetraProcessor::pushToEngine (juce::AudioBuffer<float>& buffer) noexcept
{
    // Transport state for DAW Sync. getPosition() does not allocate.
    if (auto* hostPlayHead = getPlayHead())
        if (auto pos = hostPlayHead->getPosition())
            engine.setHostPlaying (pos->getIsPlaying());

    const int numIn = getTotalNumInputChannels();
    engine.pushAudio (buffer.getArrayOfReadPointers(), juce::jmin (numIn, buffer.getNumChannels()), buffer.getNumSamples());

    // Clear any output channels that have no matching input (never happens with
    // our layouts, but keeps the contract "output == input" airtight).
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

void LumetraProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    pushToEngine (buffer);   // meters always see the original signal
    applyMonitor (buffer);   // then the (listening-only) monitor section

    // Audio passes through untouched. In the standalone app the input is a
    // measurement source (e.g. a loopback device), so we mute unless monitoring.
    if (wrapperType == wrapperType_Standalone && ! standaloneMonitoring.load (std::memory_order_relaxed))
        buffer.clear();
}

void LumetraProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Host bypass: keep metering (a meter is still useful while bypassed), audio untouched.
    pushToEngine (buffer);
}

juce::AudioProcessorEditor* LumetraProcessor::createEditor()
{
    return new LumetraEditor (*this);
}

void LumetraProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    const auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void LumetraProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            stateController.getLayout();
            undoManager.clearUndoHistory();
        }
}
} // namespace lumetra

// Plugin entry point required by the JUCE wrappers.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new lumetra::LumetraProcessor();
}
