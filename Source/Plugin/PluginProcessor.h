#pragma once
/*
    PluginProcessor.h
    -----------------
    Audio side of Lumetra Meter Suite.

      * Pass-through with zero latency. The only thing that can change the audio
        is the MONITOR section (Stereo / Mono / L / R), a listening aid for mono
        compatibility checks:
          - meters always measure the original signal (they are fed first);
          - it is ignored during offline rendering (isNonRealtime()), so a bounce
            can never be printed in mono by accident;
          - it is not a saved parameter: sessions always open in Stereo;
          - mode changes crossfade over 20 ms (no clicks).
      * processBlock() only reads the transport state and pushes the block into
        the AnalysisEngine's lock-free FIFO — no allocation, no locks, no DSP.
      * Supports any matching in/out layout from mono to 12 channels (7.1.4).
*/
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "StateController.h"
#include "PresetManager.h"
#include "DSP/AnalysisEngine.h"

namespace lumetra
{
class LumetraProcessor : public juce::AudioProcessor
{
public:
    LumetraProcessor();
    ~LumetraProcessor() override;

    //== AudioProcessor =========================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //== Accessors for the editor ===============================================
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    StateController& getStateController() noexcept { return stateController; }
    PresetManager& getPresetManager() noexcept { return presetManager; }
    dsp::AnalysisEngine& getEngine() noexcept { return engine; }

    //== Monitor section =========================================================
    enum class MonitorMode { stereo = 0, mono, left, right };
    void setMonitorMode (MonitorMode m) noexcept { monitorMode.store ((int) m, std::memory_order_relaxed); }
    MonitorMode getMonitorMode() const noexcept   { return (MonitorMode) monitorMode.load (std::memory_order_relaxed); }

    /** Standalone only: when false (default) the output is muted to avoid feedback. */
    std::atomic<bool> standaloneMonitoring { false };

private:
    void pushToEngine (juce::AudioBuffer<float>&) noexcept;
    void applyMonitor (juce::AudioBuffer<float>&) noexcept;

    std::atomic<int> monitorMode { (int) MonitorMode::stereo };
    // 2x2 output matrix {LL, LR, RL, RR} (outL = LL*L + LR*R, outR = RL*L + RR*R), smoothed.
    std::array<juce::SmoothedValue<float>, 4> monitorMatrix;

    juce::UndoManager undoManager { 30000, 50 };
    juce::AudioProcessorValueTreeState apvts;
    dsp::AnalysisEngine engine;
    StateController stateController;
    PresetManager presetManager;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumetraProcessor)
};
} // namespace lumetra
