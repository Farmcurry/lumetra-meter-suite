#pragma once
/*
    AnalysisEngine.h
    ----------------
    The heart of the plugin's real-time design:

        audio thread ──(MultiChannelFifo, lock-free)──> analysis thread ──> GUI / GL
             │                                                │
          push only                                 loudness, true peak, RMS,
     (no alloc, no locks)                           VU, correlation, FFT, RTA,
                                                    spectrogram columns

    The audio thread only copies samples into a pre-allocated FIFO. A dedicated
    background thread pulls them and runs every measurement. Results go to the
    GUI through wait-free TripleBuffers (snapshots), ItemFifos (goniometer
    points, spectrogram columns) and an atomic history ring.

    prepare() / release() run on the message thread while the audio callback is
    stopped; they stop and restart the analysis thread around re-allocation.
*/
#include "LockFree.h"
#include "MeterResults.h"
#include "LoudnessMeter.h"
#include "TruePeak.h"
#include "VuBallistics.h"
#include "ThirdOctaveBank.h"
#include "SpectrumAnalyzer.h"
#include "Plugin/Parameters.h"

namespace lumetra::dsp
{
class AnalysisEngine : private juce::Thread
{
public:
    explicit AnalysisEngine (ParamRefs params);
    ~AnalysisEngine() override;

    //== message thread =========================================================
    void prepare (double sampleRate, const juce::AudioChannelSet& layout, int numChannels);
    void release();
    void requestReset() noexcept           { resetRequested.store (true); }
    void setPaused (bool p) noexcept       { paused.store (p); }
    bool isPaused() const noexcept         { return paused.load(); }
    /** False until the host has called prepareToPlay (e.g. no audio device). */
    bool isRunning() const noexcept        { return prepared.load(); }

    //== audio thread (real-time safe) ==========================================
    void pushAudio (const float* const* data, int numInputChannels, int numSamples) noexcept
    {
        if (prepared.load (std::memory_order_acquire))
            inputFifo.push (data, numInputChannels, numSamples);
    }
    void setHostPlaying (bool isPlaying) noexcept { hostPlaying.store (isPlaying, std::memory_order_relaxed); }

    //== GUI side (single consumer) =============================================
    bool fetchMeters() noexcept                        { return meterBuffer.fetch(); }
    const MeterSnapshot& getMeters() const noexcept    { return meterBuffer.read(); }
    bool fetchSpectrum() noexcept                      { return spectrumBuffer.fetch(); }
    const SpectrumSnapshot& getSpectrum() const noexcept { return spectrumBuffer.read(); }

    LoudnessHistory& getHistory() noexcept             { return history; }
    StereoHistory& getStereoHistory() noexcept         { return stereoHistory; }
    ItemFifo<float>& getGonioFifo() noexcept           { return gonioFifo; }
    ItemFifo<uint8_t>& getSpectrogramFifo() noexcept   { return spectrogramFifo; }
    /** Incremented whenever existing spectrogram columns become invalid (reset / time-scale change). */
    uint32_t getSpectrogramGeneration() const noexcept { return spectrogramGeneration.load(); }

    double getSampleRate() const noexcept              { return currentSampleRate.load(); }
    int getNumChannels() const noexcept                { return currentNumChannels.load(); }
    juce::String getLayoutDescription() const;
    /** Abbreviated channel names ("L", "R", "C", "LFE", "Ls" ...). Message thread. */
    juce::StringArray getChannelNames() const;

private:
    void run() override;
    void processChunk (int numSamples, bool realAudio) noexcept;
    void resetMeasurements() noexcept;
    void publishMeters() noexcept;
    void computeSpectrum() noexcept;
    void computeSpectrogramColumn() noexcept;
    void updateSpectrogramMapping (int fftOrder) noexcept;
    float holdAndDecay (float value, float& hold, float& timer, float dt, float holdSeconds) noexcept;

    ParamRefs params;
    MultiChannelFifo inputFifo;
    std::atomic<bool> prepared { false }, resetRequested { false }, paused { false }, hostPlaying { false };
    std::atomic<double> currentSampleRate { 48000.0 };
    std::atomic<int> currentNumChannels { 2 };
    juce::AudioChannelSet currentLayout;
    juce::CriticalSection layoutLock; // message thread only (layout description)

    // ---- analysis-thread state -------------------------------------------------
    static constexpr int maxChunk = 1024;
    juce::AudioBuffer<float> scratch;
    std::vector<float> mono, leftView, rightView;
    double fs = 48000.0;
    int numChannels = 2;

    LoudnessMeter loudness;
    TruePeakDetector truePeak;
    std::array<VuBallistics, 2> vu;
    ThirdOctaveBank rta;
    SpectrumAnalyzer analyzer;

    struct ChannelState
    {
        float peakDisplay = 0.0f, peakHold = 0.0f, peakHoldTimer = 0.0f, peakMax = 0.0f;
        float tpDisplay = 0.0f, tpHold = 0.0f, tpHoldTimer = 0.0f, tpMax = 0.0f;
        std::vector<double> rmsRing;  // 5 ms sub-block sums of squares
        int rmsRingPos = 0, rmsRingFill = 0, rmsSubPos = 0;
        double rmsSubAcc = 0.0;
        float rms = 0.0f, rmsMax = 0.0f;
    };
    std::array<ChannelState, kMaxChannels> chans;
    int rmsSubLength = 240;

    std::array<float, 2> vuMax {};
    std::array<uint32_t, 2> clipCount {};
    double corrLR = 0.0, corrLL = 0.0, corrRR = 0.0, corrCoeff = 0.0;
    // 50 ms slices for the stereo history
    double sliceLR = 0.0, sliceLL = 0.0, sliceRR = 0.0;
    int sliceCount = 0, sliceLength = 2400;

    // PSR: per-100 ms true-peak maxima over the last 3 s
    std::array<float, 30> tpSteps {};
    int tpStepPos = 0;
    float tpSinceStep = 0.0f;
    float programTruePeakMax = 0.0f;

    // Goniometer point batching
    std::vector<float> gonioBlock;
    int gonioCount = 0, gonioDecimation = 1, gonioPhase = 0;

    // FFT line
    double samplesSinceSpectrum = 0.0;
    int lastFftOrder = -1, lastFftWindow = -1, lastFftChannel = -1, lastAveraging = -1;
    std::array<std::vector<float>, 2> avgPower;
    std::vector<float> peakPowerDb, peakTimer, tempPower;
    double averageCount = 0.0;
    std::array<float, kNumRtaBands> rtaHold {}, rtaHoldTimer {}, rtaMax {};

    // Spectrogram
    double samplesSinceColumn = 0.0;
    float lastSgHistory = -1.0f;
    int sgOrder = -1;
    std::vector<int> rowBinLo, rowBinHi;
    std::vector<float> rowBinPos;
    std::vector<float> sgPower;

    double samplesSincePublish = 0.0;
    double lastRealAudioMs = 0.0;

    // ---- outputs -----------------------------------------------------------------
    TripleBuffer<MeterSnapshot> meterBuffer;
    TripleBuffer<SpectrumSnapshot> spectrumBuffer;
    LoudnessHistory history;
    StereoHistory stereoHistory;
    ItemFifo<float> gonioFifo { 128, 1 + 2 * kGonioBlock };
    ItemFifo<uint8_t> spectrogramFifo { 2048, kSpectrogramRows };
    std::atomic<uint32_t> spectrogramGeneration { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalysisEngine)
};
} // namespace lumetra::dsp
