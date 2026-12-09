#pragma once
/*
    Parameters.h
    ------------
    Every user setting is an APVTS parameter so that it is saved in the plugin
    state, captured by presets / A-B snapshots, and undoable via UndoManager.
    Apart from "power" they are marked non-automatable: they are display
    settings, not audio processing controls.

    Layout data (divider positions, collapsed panels, window size) lives in a
    separate ValueTree child of the APVTS state (see StateController).
*/
#include <juce_audio_processors/juce_audio_processors.h>

namespace lumetra
{
namespace ids
{
    // global
    inline constexpr const char* power        = "power";
    inline constexpr const char* fps          = "fps";
    inline constexpr const char* tvMode       = "tvMode";
    inline constexpr const char* aspectLock   = "aspectLock";
    // loudness
    inline constexpr const char* target       = "target";
    inline constexpr const char* customTarget = "customTarget";
    inline constexpr const char* tolerance    = "targetTolerance";
    inline constexpr const char* gatingMode   = "gatingMode";
    inline constexpr const char* tpLimit      = "tpLimit";
    inline constexpr const char* histSpan     = "histSpan";
    inline constexpr const char* histScale    = "histScale";
    inline constexpr const char* dawSync      = "dawSync";
    inline constexpr const char* autoScroll   = "autoScroll";
    // peak / rms
    inline constexpr const char* meterScale   = "meterScale";
    inline constexpr const char* tpMode       = "tpMode";
    inline constexpr const char* peakHold     = "peakHold";
    inline constexpr const char* rmsWindow    = "rmsWindow";
    // goniometer
    inline constexpr const char* gonioAutoGain = "gonioAutoGain";
    inline constexpr const char* gonioDecay   = "gonioDecay";
    // stereo history
    inline constexpr const char* stHistSpan   = "stHistSpan";
    inline constexpr const char* stBalRange   = "stBalRange";
    // vu
    inline constexpr const char* vuLineUp     = "vuLineUp";
    inline constexpr const char* vuReference  = "vuReference";
    // rta
    inline constexpr const char* rtaMin       = "rtaMin";
    inline constexpr const char* rtaMax       = "rtaMax";
    inline constexpr const char* rtaHold      = "rtaHold";
    inline constexpr const char* rtaAvg       = "rtaAvg";
    // fft
    inline constexpr const char* fftShow      = "fftShow";
    inline constexpr const char* fftSize      = "fftSize";
    inline constexpr const char* fftWindow    = "fftWindow";
    inline constexpr const char* fftSlope     = "fftSlope";
    inline constexpr const char* fftPeak      = "fftPeak";
    inline constexpr const char* fftChannel   = "fftChannel";
    // spectrogram
    inline constexpr const char* sgDirection  = "sgDirection";
    inline constexpr const char* sgHistory    = "sgHistory";
    inline constexpr const char* sgMinDb      = "sgMinDb";
    inline constexpr const char* sgMaxDb      = "sgMaxDb";
    inline constexpr const char* sgColormap   = "sgColormap";
    inline constexpr const char* stacked      = "spectrumStacked";
} // namespace ids

/** Choice indices, kept in sync with createParameterLayout(). */
namespace choice
{
    enum Target   { ebu = 0, atsc, streaming, podcast, custom };
    enum Gating   { program = 0, dialogue };
    enum Span     { s10 = 0, s30, m1, m5, m10 };
    enum Scale    { relative = 0, absolute };
    enum Meter    { linear = 0, nonLinear };
    enum Channel  { left = 0, right, mid, side, stereo };
    enum Colormap { magma = 0, inferno, viridis, grayscale };
} // namespace choice

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Programme loudness target in LUFS for the current target choice. */
float targetLufs (const juce::AudioProcessorValueTreeState&);

/** Fast, lock-free access to parameter values from the analysis thread. */
struct ParamRefs
{
    explicit ParamRefs (juce::AudioProcessorValueTreeState&);

    std::atomic<float>* power;
    std::atomic<float>* dawSync;
    std::atomic<float>* gatingMode;
    std::atomic<float>* peakHold;
    std::atomic<float>* rmsWindow;
    std::atomic<float>* rtaHold;
    std::atomic<float>* rtaAvg;
    std::atomic<float>* fftSize;
    std::atomic<float>* fftWindow;
    std::atomic<float>* fftChannel;
    std::atomic<float>* sgHistory;
    std::atomic<float>* fps;

    static float get (const std::atomic<float>* p) noexcept { return p->load (std::memory_order_relaxed); }
    static int   getInt (const std::atomic<float>* p) noexcept { return (int) std::lround (get (p)); }
    static bool  getBool (const std::atomic<float>* p) noexcept { return get (p) >= 0.5f; }
};
} // namespace lumetra
