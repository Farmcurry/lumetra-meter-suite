#include "Parameters.h"

namespace lumetra
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;

namespace
{
    juce::AudioParameterFloatAttributes floatAttr (const juce::String& unit, int decimals = 1)
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel (unit)
            .withAutomatable (false)
            .withStringFromValueFunction ([decimals, unit] (float v, int) { return juce::String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); });
    }

    auto choiceAttr() { return juce::AudioParameterChoiceAttributes().withAutomatable (false); }
    auto boolAttr()   { return juce::AudioParameterBoolAttributes().withAutomatable (false); }

    void addFloat (juce::AudioProcessorValueTreeState::ParameterLayout& l, const char* id, const char* name,
                   float lo, float hi, float step, float def, const juce::String& unit, int decimals = 1)
    {
        l.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, step), def, floatAttr (unit, decimals)));
    }

    void addChoice (juce::AudioProcessorValueTreeState::ParameterLayout& l, const char* id, const char* name,
                    const juce::StringArray& items, int def)
    {
        l.add (std::make_unique<APC> (juce::ParameterID { id, 1 }, name, items, def, choiceAttr()));
    }

    void addBool (juce::AudioProcessorValueTreeState::ParameterLayout& l, const char* id, const char* name, bool def)
    {
        l.add (std::make_unique<APB> (juce::ParameterID { id, 1 }, name, def, boolAttr()));
    }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    // ---- Global ---------------------------------------------------------------
    l.add (std::make_unique<APB> (juce::ParameterID { ids::power, 1 }, "Metering On", true));
    addChoice (l, ids::fps, "Frame Rate", { "30 fps", "60 fps" }, 1);
    addBool   (l, ids::tvMode, "Large Text / TV Mode", false);
    addBool   (l, ids::aspectLock, "Lock 16:9 Aspect", true);

    // ---- Loudness -------------------------------------------------------------
    addChoice (l, ids::target, "Loudness Target",
               { "-23 LUFS (EBU R128)", "-24 LKFS (ATSC A/85)", "-14 LUFS (Streaming)", "-16 LUFS (Podcast)", "Custom" }, 0);
    addFloat  (l, ids::customTarget, "Custom Target", -36.0f, -5.0f, 0.5f, -18.0f, "LUFS");
    addFloat  (l, ids::tolerance, "Over-Target Tolerance", 0.0f, 5.0f, 0.1f, 1.0f, "LU");
    addChoice (l, ids::gatingMode, "Gating Mode", { "Program", "Dialogue" }, 0);
    addFloat  (l, ids::tpLimit, "True Peak Limit", -9.0f, 0.0f, 0.1f, -1.0f, "dBTP");
    addChoice (l, ids::histSpan, "History Span", { "10 s", "30 s", "1 min", "5 min", "10 min" }, 2);
    addChoice (l, ids::histScale, "History Scale", { "Relative", "Absolute" }, 0);
    addBool   (l, ids::dawSync, "DAW Sync", false);
    addBool   (l, ids::autoScroll, "Auto Scroll", true);

    // ---- Peak / RMS -----------------------------------------------------------
    addChoice (l, ids::meterScale, "Meter Scale", { "Linear", "Non-Linear" }, 1);
    addBool   (l, ids::tpMode, "True Peak Bars", false);
    addFloat  (l, ids::peakHold, "Peak Hold", 0.0f, 20.0f, 0.1f, 2.0f, "s");
    addFloat  (l, ids::rmsWindow, "RMS Window", 50.0f, 3000.0f, 5.0f, 300.0f, "ms", 0);

    // ---- Goniometer -----------------------------------------------------------
    addBool   (l, ids::gonioAutoGain, "Goniometer Auto Gain", true);
    addFloat  (l, ids::gonioDecay, "Goniometer Persistence", 0.05f, 1.5f, 0.01f, 0.3f, "s", 2);

    // ---- Stereo history ---------------------------------------------------------
    addChoice (l, ids::stHistSpan, "Stereo History Span", { "10 s", "30 s", "1 min", "5 min", "10 min" }, 1);
    addChoice (l, ids::stBalRange, "Balance History Range", { "+/-3 dB", "+/-6 dB", "+/-12 dB" }, 1);

    // ---- VU -------------------------------------------------------------------
    addFloat  (l, ids::vuLineUp, "VU Line-Up", 0.0f, 24.0f, 0.5f, 4.0f, "dBu");
    addFloat  (l, ids::vuReference, "VU Reference", -24.0f, -6.0f, 0.5f, -18.0f, "dBFS");

    // ---- RTA ------------------------------------------------------------------
    addFloat  (l, ids::rtaMin, "RTA Min", -120.0f, -30.0f, 1.0f, -90.0f, "dB", 0);
    addFloat  (l, ids::rtaMax, "RTA Max", -20.0f, 12.0f, 1.0f, 0.0f, "dB", 0);
    addFloat  (l, ids::rtaHold, "RTA Peak Hold", 0.0f, 20.0f, 0.1f, 2.0f, "s");
    addChoice (l, ids::rtaAvg, "Averaging", { "Real Time", "Fast", "Slow", "Infinite" }, 1);

    // ---- FFT ------------------------------------------------------------------
    addBool   (l, ids::fftShow, "FFT Line", true);
    addChoice (l, ids::fftSize, "FFT Size", { "2048", "4096", "8192", "16384", "32768" }, 2);
    addChoice (l, ids::fftWindow, "FFT Window", { "Hann", "Blackman-Harris" }, 1);
    addChoice (l, ids::fftSlope, "FFT Slope", { "0 dB/oct", "3 dB/oct", "4.5 dB/oct" }, 0);
    addBool   (l, ids::fftPeak, "FFT Peak Hold", true);
    addChoice (l, ids::fftChannel, "FFT Channel", { "Left", "Right", "Mid", "Side", "Stereo" }, 2);

    // ---- Spectrogram ----------------------------------------------------------
    addChoice (l, ids::sgDirection, "Spectrogram Scroll", { "Horizontal", "Vertical" }, 0);
    addFloat  (l, ids::sgHistory, "Spectrogram History", 2.0f, 60.0f, 0.5f, 15.0f, "s");
    addFloat  (l, ids::sgMinDb, "Spectrogram Floor", -140.0f, -40.0f, 1.0f, -100.0f, "dB", 0);
    addFloat  (l, ids::sgMaxDb, "Spectrogram Ceiling", -40.0f, 12.0f, 1.0f, 0.0f, "dB", 0);
    addChoice (l, ids::sgColormap, "Colour Map", { "Magma", "Inferno", "Viridis", "Grayscale" }, 0);
    addBool   (l, ids::stacked, "Stack Spectrum Views", false);

    return l;
}

float targetLufs (const juce::AudioProcessorValueTreeState& s)
{
    switch ((int) s.getRawParameterValue (ids::target)->load())
    {
        case choice::ebu:       return -23.0f;
        case choice::atsc:      return -24.0f;
        case choice::streaming: return -14.0f;
        case choice::podcast:   return -16.0f;
        default:                return s.getRawParameterValue (ids::customTarget)->load();
    }
}

ParamRefs::ParamRefs (juce::AudioProcessorValueTreeState& s)
    : power      (s.getRawParameterValue (ids::power)),
      dawSync    (s.getRawParameterValue (ids::dawSync)),
      gatingMode (s.getRawParameterValue (ids::gatingMode)),
      peakHold   (s.getRawParameterValue (ids::peakHold)),
      rmsWindow  (s.getRawParameterValue (ids::rmsWindow)),
      rtaHold    (s.getRawParameterValue (ids::rtaHold)),
      rtaAvg     (s.getRawParameterValue (ids::rtaAvg)),
      fftSize    (s.getRawParameterValue (ids::fftSize)),
      fftWindow  (s.getRawParameterValue (ids::fftWindow)),
      fftChannel (s.getRawParameterValue (ids::fftChannel)),
      sgHistory  (s.getRawParameterValue (ids::sgHistory)),
      fps        (s.getRawParameterValue (ids::fps))
{
}
} // namespace lumetra
