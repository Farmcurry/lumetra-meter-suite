#include "AnalysisEngine.h"
#include "ChannelWeights.h"

namespace lumetra::dsp
{
namespace
{
    constexpr float kPeakReleaseDbPerSec = 12.0f; // IEC type I-ish fall-back (~20 dB in 1.7 s)
    constexpr float kRmsSubBlockSeconds = 0.005f;
    constexpr int   kMaxRmsSubBlocks = 3000 / 5 + 1;
    constexpr int   kMaxSpectrogramOrder = 13; // spectrogram FFT capped at 8192 for time resolution

    inline float releaseFactor (float seconds) noexcept
    {
        return std::pow (10.0f, -kPeakReleaseDbPerSec * seconds / 20.0f);
    }

    inline float averagingTau (int mode) noexcept
    {
        return mode == 0 ? 0.030f : mode == 1 ? 0.125f : 1.0f; // real time / fast / slow
    }
} // namespace

AnalysisEngine::AnalysisEngine (ParamRefs p)
    : juce::Thread ("Lumetra analysis"), params (p)
{
    // Every GUI-facing container is sized once, here, and never reallocated.
    meterBuffer.forEachSlot ([] (MeterSnapshot&) {});
    spectrumBuffer.forEachSlot ([] (SpectrumSnapshot& s)
    {
        for (auto& t : s.traceDb) t.assign ((size_t) SpectrumAnalyzer::maxBins, kSilenceDb);
        s.peakDb.assign ((size_t) SpectrumAnalyzer::maxBins, kSilenceDb);
        s.rtaDb.fill (kSilenceDb);
        s.rtaHoldDb.fill (kSilenceDb);
        s.rtaMaxDb.fill (kSilenceDb);
    });

    for (auto& a : avgPower) a.assign ((size_t) SpectrumAnalyzer::maxBins, 0.0f);
    peakPowerDb.assign ((size_t) SpectrumAnalyzer::maxBins, kSilenceDb);
    peakTimer.assign ((size_t) SpectrumAnalyzer::maxBins, 0.0f);
    tempPower.assign ((size_t) SpectrumAnalyzer::maxBins, 0.0f);
    sgPower.assign ((size_t) SpectrumAnalyzer::maxBins, 0.0f);
    rowBinLo.assign (kSpectrogramRows, 0);
    rowBinHi.assign (kSpectrogramRows, 0);
    rowBinPos.assign (kSpectrogramRows, 0.0f);
    gonioBlock.assign ((size_t) (2 * kGonioBlock), 0.0f);

    for (auto& c : chans)
        c.rmsRing.assign (kMaxRmsSubBlocks, 0.0);
}

AnalysisEngine::~AnalysisEngine()
{
    release();
}

juce::String AnalysisEngine::getLayoutDescription() const
{
    const juce::ScopedLock sl (layoutLock);
    return describeLayout (currentLayout, currentNumChannels.load());
}

juce::StringArray AnalysisEngine::getChannelNames() const
{
    const juce::ScopedLock sl (layoutLock);
    juce::StringArray names;
    const int n = currentNumChannels.load();
    for (int i = 0; i < n; ++i)
    {
        if (currentLayout.size() == n && ! currentLayout.isDiscreteLayout())
            names.add (juce::AudioChannelSet::getAbbreviatedChannelTypeName (currentLayout.getTypeOfChannel (i)));
        else
            names.add (n == 1 ? "M" : n == 2 ? (i == 0 ? "L" : "R") : juce::String (i + 1));
    }
    return names;
}

void AnalysisEngine::prepare (double sampleRate, const juce::AudioChannelSet& layout, int numInputChannels)
{
    release(); // stop the thread before touching analysis state

    fs = sampleRate > 0 ? sampleRate : 48000.0;
    numChannels = juce::jlimit (1, kMaxChannels, numInputChannels);
    {
        const juce::ScopedLock sl (layoutLock);
        currentLayout = layout;
    }
    currentSampleRate.store (fs);
    currentNumChannels.store (numChannels);

    // One second of headroom between the audio and the analysis thread.
    inputFifo.prepare (numChannels, juce::jmax (32768, (int) (fs * 1.0)));
    scratch.setSize (numChannels, maxChunk, false, true, false);
    mono.assign (maxChunk, 0.0f);
    leftView.assign (maxChunk, 0.0f);
    rightView.assign (maxChunk, 0.0f);

    loudness.prepare (fs, loudnessWeightsForLayout (layout, numChannels));
    truePeak.prepare (numChannels);
    for (auto& v : vu) v.prepare (fs);
    rta.prepare (fs);
    rmsSubLength = juce::jmax (1, (int) std::lround (fs * kRmsSubBlockSeconds));
    gonioDecimation = juce::jmax (1, (int) std::lround (fs / 48000.0));
    sliceLength = juce::jmax (1, (int) std::lround (fs / StereoHistory::pointsPerSecond));
    lastFftOrder = -1;
    sgOrder = -1;

    resetMeasurements();

    prepared.store (true, std::memory_order_release);
    startThread (juce::Thread::Priority::normal);
}

void AnalysisEngine::release()
{
    prepared.store (false, std::memory_order_release);
    stopThread (2000);
}

void AnalysisEngine::resetMeasurements() noexcept
{
    loudness.reset();
    truePeak.reset();
    for (auto& v : vu) v.reset();
    rta.reset();
    analyzer.reset();

    for (auto& c : chans)
    {
        c.peakDisplay = c.peakHold = c.peakHoldTimer = c.peakMax = 0.0f;
        c.tpDisplay = c.tpHold = c.tpHoldTimer = c.tpMax = 0.0f;
        std::fill (c.rmsRing.begin(), c.rmsRing.end(), 0.0);
        c.rmsRingPos = c.rmsRingFill = c.rmsSubPos = 0;
        c.rmsSubAcc = 0.0;
        c.rms = c.rmsMax = 0.0f;
    }

    vuMax.fill (0.0f);
    clipCount.fill (0);
    corrLR = corrLL = corrRR = 0.0;
    corrCoeff = 1.0 - std::exp (-1.0 / (0.3 * fs)); // 300 ms integration
    tpSteps.fill (0.0f);
    tpStepPos = 0;
    tpSinceStep = 0.0f;
    programTruePeakMax = 0.0f;

    for (auto& a : avgPower) std::fill (a.begin(), a.end(), 0.0f);
    std::fill (peakPowerDb.begin(), peakPowerDb.end(), kSilenceDb);
    std::fill (peakTimer.begin(), peakTimer.end(), 0.0f);
    averageCount = 0.0;
    rtaHold.fill (kSilenceDb);
    rtaHoldTimer.fill (0.0f);
    rtaMax.fill (kSilenceDb);

    history.reset();
    stereoHistory.reset();
    sliceLR = sliceLL = sliceRR = 0.0;
    sliceCount = 0;
    spectrogramGeneration.fetch_add (1);
}

//==============================================================================
void AnalysisEngine::run()
{
    juce::ScopedNoDenormals noDenormals;
    double lastAudioMs = juce::Time::getMillisecondCounterHiRes();

    while (! threadShouldExit())
    {
        const int ready = inputFifo.getNumReady();

        if (ready > 0)
        {
            const int n = inputFifo.pull (scratch, juce::jmin (ready, maxChunk));
            processChunk (n, true);
            lastAudioMs = lastRealAudioMs = juce::Time::getMillisecondCounterHiRes();

            if (inputFifo.getNumReady() == 0 || samplesSincePublish >= fs / 240.0)
                publishMeters();
            continue;
        }

        // No audio (host stopped calling processBlock): let peak bars, VU needles
        // and the goniometer fall back to rest, without touching loudness statistics.
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (now - lastAudioMs > 60.0)
        {
            const int n = juce::jmin (maxChunk, (int) (fs * 0.02));
            scratch.clear();
            processChunk (n, false);
            publishMeters();
            lastAudioMs = now - 40.0; // next idle tick in ~20 ms
        }

        wait (3);
    }
}

float AnalysisEngine::holdAndDecay (float value, float& hold, float& timer, float dt, float holdSeconds) noexcept
{
    if (value >= hold || holdSeconds <= 0.0f)
    {
        hold = value;
        timer = holdSeconds;
    }
    else if ((timer -= dt) <= 0.0f)
    {
        hold = juce::jmax (value, hold * releaseFactor (dt));
    }
    return hold;
}

void AnalysisEngine::processChunk (int n, bool realAudio) noexcept
{
    if (resetRequested.exchange (false))
        resetMeasurements();

    if (! ParamRefs::getBool (params.power))
        return; // metering off: drain the FIFO, measure nothing

    const float dt = (float) n / (float) fs;
    const bool integrate = realAudio && ! paused.load()
                        && (! ParamRefs::getBool (params.dawSync) || hostPlaying.load (std::memory_order_relaxed));

    const float* const* data = scratch.getArrayOfReadPointers();
    const float* L = data[0];
    const float* R = numChannels > 1 ? data[1] : data[0];

    // ---- Loudness (BS.1770) ----------------------------------------------------
    if (realAudio)
    {
        loudness.setIntegrationEnabled (integrate);
        loudness.process (data, numChannels, n);
    }

    // ---- Sample peak, true peak, RMS -------------------------------------------
    const float holdSeconds = ParamRefs::get (params.peakHold);
    const int rmsBlocks = juce::jlimit (1, kMaxRmsSubBlocks, (int) std::lround (ParamRefs::get (params.rmsWindow) / 5.0f));
    const float release = releaseFactor (dt);
    float chunkTruePeak = 0.0f;

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto& c = chans[(size_t) ch];
        const float* x = data[ch];

        const auto range = juce::FloatVectorOperations::findMinAndMax (x, n);
        const float samplePeak = juce::jmax (range.getEnd(), -range.getStart());
        const float tp = truePeak.processBlock (ch, x, n);
        chunkTruePeak = juce::jmax (chunkTruePeak, tp);

        c.peakDisplay = juce::jmax (samplePeak, c.peakDisplay * release);
        c.tpDisplay = juce::jmax (tp, c.tpDisplay * release);
        holdAndDecay (c.peakDisplay, c.peakHold, c.peakHoldTimer, dt, holdSeconds);
        holdAndDecay (c.tpDisplay, c.tpHold, c.tpHoldTimer, dt, holdSeconds);

        if (integrate)
        {
            c.peakMax = juce::jmax (c.peakMax, samplePeak);
            c.tpMax = juce::jmax (c.tpMax, tp);
        }

        // RMS over a sliding window built from 5 ms sub-blocks.
        for (int i = 0; i < n; ++i)
        {
            c.rmsSubAcc += (double) x[i] * (double) x[i];
            if (++c.rmsSubPos >= rmsSubLength)
            {
                c.rmsRing[(size_t) c.rmsRingPos] = c.rmsSubAcc;
                c.rmsRingPos = (c.rmsRingPos + 1) % kMaxRmsSubBlocks;
                c.rmsRingFill = juce::jmin (c.rmsRingFill + 1, kMaxRmsSubBlocks);
                c.rmsSubAcc = 0.0;
                c.rmsSubPos = 0;

                double sum = 0.0;
                for (int k = 1; k <= rmsBlocks; ++k)
                    sum += c.rmsRing[(size_t) ((c.rmsRingPos - k + kMaxRmsSubBlocks) % kMaxRmsSubBlocks)];
                c.rms = (float) std::sqrt (sum / (double) (rmsBlocks * rmsSubLength));
                if (integrate)
                    c.rmsMax = juce::jmax (c.rmsMax, c.rms);
            }
        }
    }

    if (integrate)
        programTruePeakMax = juce::jmax (programTruePeakMax, chunkTruePeak);
    tpSinceStep = juce::jmax (tpSinceStep, chunkTruePeak);

    // History and PSR window advance with every 100 ms loudness step.
    if (realAudio)
    {
        for (int s = 0; s < loudness.getNumSteps(); ++s)
        {
            const auto& step = loudness.getStep (s);
            if (step.integrating)
                history.push (step.momentary, step.shortTerm);
            tpSteps[(size_t) tpStepPos] = tpSinceStep;
            tpStepPos = (tpStepPos + 1) % (int) tpSteps.size();
            tpSinceStep = 0.0f;
        }
    }

    // ---- VU, correlation, balance, goniometer ----------------------------------
    for (int c = 0; c < 2; ++c)
    {
        const float* x = c == 0 ? L : R;
        const float level = vu[(size_t) c].process (x, n);
        if (integrate)
            vuMax[(size_t) c] = juce::jmax (vuMax[(size_t) c], level);

        for (int i = 0; i < n; ++i)
            if (std::abs (x[i]) >= 0.9999f) { ++clipCount[(size_t) c]; break; }
    }

    const double k = corrCoeff;
    for (int i = 0; i < n; ++i)
    {
        const double l = L[i], r = R[i];
        corrLR += k * (l * r - corrLR);
        corrLL += k * (l * l - corrLL);
        corrRR += k * (r * r - corrRR);

        // Stereo history: un-smoothed 50 ms slices (real audio only, so the
        // history pauses while the host is stopped).
        if (realAudio)
        {
            sliceLR += l * r;
            sliceLL += l * l;
            sliceRR += r * r;
            if (++sliceCount >= sliceLength)
            {
                const double energy = sliceLL + sliceRR;
                if (energy > 1.0e-9 * sliceLength) // about -90 dBFS: below that the slice counts as silence
                {
                    const double balanceDb = 10.0 * std::log10 ((sliceRR + 1.0e-20) / (sliceLL + 1.0e-20));
                    const double denom = std::sqrt (sliceLL * sliceRR);
                    const double c = denom > 1.0e-20 ? juce::jlimit (-1.0, 1.0, sliceLR / denom) : 0.0;
                    stereoHistory.push ((float) juce::jlimit (-60.0, 60.0, balanceDb), (float) c);
                }
                else
                {
                    stereoHistory.push (std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::quiet_NaN());
                }
                sliceLR = sliceLL = sliceRR = 0.0;
                sliceCount = 0;
            }
        }

        if (++gonioPhase >= gonioDecimation)
        {
            gonioPhase = 0;
            gonioBlock[(size_t) (2 * gonioCount)] = L[i];
            gonioBlock[(size_t) (2 * gonioCount + 1)] = R[i];
            if (++gonioCount == kGonioBlock)
            {
                if (auto* item = gonioFifo.beginWrite())
                {
                    item[0] = (float) kGonioBlock;
                    std::copy (gonioBlock.begin(), gonioBlock.end(), item + 1);
                    gonioFifo.endWrite();
                }
                gonioCount = 0;
            }
        }
    }

    // ---- Spectrum analysis (real audio only: frozen while the host is stopped) --
    if (realAudio)
    {
        // Mono signal for the RTA follows the FFT channel mode (Stereo -> Mid).
        const int mode = ParamRefs::getInt (params.fftChannel);
        for (int i = 0; i < n; ++i)
            mono[(size_t) i] = mode == choice::left ? L[i] : mode == choice::right ? R[i]
                             : mode == choice::side ? 0.5f * (L[i] - R[i]) : 0.5f * (L[i] + R[i]);

        const int avg = ParamRefs::getInt (params.rtaAvg);
        if (avg != lastAveraging)
        {
            rta.setAveraging ((ThirdOctaveBank::Averaging) avg);
            for (auto& a : avgPower) std::fill (a.begin(), a.end(), 0.0f);
            averageCount = 0.0;
            lastAveraging = avg;
        }
        rta.process (mono.data(), n);

        // Feed the FFT ring in segments so that spectrogram columns are taken at
        // exact hop positions even when the hop is shorter than the chunk.
        const float sgHistory = ParamRefs::get (params.sgHistory);
        if (! juce::approximatelyEqual (sgHistory, lastSgHistory))
        {
            lastSgHistory = sgHistory;
            spectrogramGeneration.fetch_add (1); // old columns have a different time scale
        }
        const double columnHop = juce::jmax (16.0, sgHistory * fs / (double) kSpectrogramColumns);
        const int fpsValue = ParamRefs::getInt (params.fps) == 0 ? 30 : 60;
        const double spectrumHop = fs / (double) fpsValue;

        int done = 0;
        while (done < n)
        {
            const int seg = juce::jmin (n - done, juce::jmax (1, (int) std::ceil (columnHop - samplesSinceColumn)));
            analyzer.pushSamples (L + done, R + done, seg);
            done += seg;
            samplesSinceColumn += seg;
            samplesSinceSpectrum += seg;

            if (samplesSinceColumn >= columnHop)
            {
                samplesSinceColumn -= columnHop;
                computeSpectrogramColumn();
            }
        }

        if (samplesSinceSpectrum >= spectrumHop)
        {
            samplesSinceSpectrum = std::fmod (samplesSinceSpectrum, spectrumHop);
            computeSpectrum();
        }
    }

    samplesSincePublish += n;
}

//==============================================================================
void AnalysisEngine::publishMeters() noexcept
{
    samplesSincePublish = 0.0;
    auto& m = meterBuffer.getWriteSlot();

    const bool active = ParamRefs::getBool (params.power);
    m.active = active;
    m.paused = paused.load();
    m.receivingAudio = juce::Time::getMillisecondCounterHiRes() - lastRealAudioMs < 500.0;
    m.hostPlaying = hostPlaying.load (std::memory_order_relaxed);
    m.integrating = active && ! m.paused && (! ParamRefs::getBool (params.dawSync) || m.hostPlaying);
    m.numChannels = numChannels;
    m.sampleRate = fs;
    m.droppedFrames = inputFifo.getDroppedFrames();

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const auto& c = chans[(size_t) ch];
        auto& o = m.channels[(size_t) ch];
        o.peakDb = gainToDb (c.peakDisplay);
        o.peakHoldDb = gainToDb (c.peakHold);
        o.peakMaxDb = gainToDb (c.peakMax);
        o.truePeakDb = gainToDb (c.tpDisplay);
        o.truePeakHoldDb = gainToDb (c.tpHold);
        o.truePeakMaxDb = gainToDb (c.tpMax);
        o.rmsDb = gainToDb (c.rms);
        o.rmsMaxDb = gainToDb (c.rmsMax);
    }

    auto clampDb = [] (double v) { return (float) juce::jmax (-200.0, v); };
    const bool dialogue = ParamRefs::getInt (params.gatingMode) == choice::dialogue;

    m.momentary = clampDb (loudness.getMomentary());
    m.momentaryMax = clampDb (loudness.getMomentaryMax());
    m.shortTerm = clampDb (loudness.getShortTerm());
    m.shortTermMax = clampDb (loudness.getShortTermMax());
    m.integrated = clampDb (dialogue ? loudness.getIntegratedDialogue() : loudness.getIntegrated());
    m.lra = (float) loudness.getLoudnessRange();
    m.integrationSeconds = loudness.getIntegrationSeconds();
    m.speechRatio = (float) loudness.getSpeechRatio();
    m.truePeakMax = gainToDb (programTruePeakMax);
    m.plr = (m.integrated > -100.0f && programTruePeakMax > 0.0f) ? m.truePeakMax - m.integrated : kSilenceDb;

    float recentTp = 0.0f;
    for (auto v : tpSteps) recentTp = juce::jmax (recentTp, v);
    m.psr = (m.shortTerm > -100.0f && recentTp > 0.0f) ? gainToDb (recentTp) - m.shortTerm : kSilenceDb;

    for (int c = 0; c < 2; ++c)
    {
        m.vuLevel[(size_t) c] = vu[(size_t) c].getValue();
        m.vuMax[(size_t) c] = vuMax[(size_t) c];
        m.clipCount[(size_t) c] = clipCount[(size_t) c];
    }

    const double denom = std::sqrt (corrLL * corrRR);
    m.correlation = denom > 1.0e-12 ? (float) juce::jlimit (-1.0, 1.0, corrLR / denom) : 0.0f;
    m.balance = (corrLL + corrRR) > 1.0e-12 ? (float) ((corrRR - corrLL) / (corrRR + corrLL)) : 0.0f;

    meterBuffer.publish();
}

void AnalysisEngine::computeSpectrum() noexcept
{
    const int order = SpectrumAnalyzer::minOrder + juce::jlimit (0, SpectrumAnalyzer::numOrders - 1, ParamRefs::getInt (params.fftSize));
    const int window = ParamRefs::getInt (params.fftWindow);
    const int mode = ParamRefs::getInt (params.fftChannel);
    const int avgMode = ParamRefs::getInt (params.rtaAvg);
    const int size = 1 << order, bins = size / 2 + 1;
    const bool stereo = mode == choice::stereo;
    const int traces = stereo ? 2 : 1;

    if (order != lastFftOrder || window != lastFftWindow || mode != lastFftChannel)
    {
        for (auto& a : avgPower) std::fill (a.begin(), a.end(), 0.0f);
        std::fill (peakPowerDb.begin(), peakPowerDb.end(), kSilenceDb);
        averageCount = 0.0;
        lastFftOrder = order; lastFftWindow = window; lastFftChannel = mode;
    }

    const float frameDt = ParamRefs::getInt (params.fps) == 0 ? 1.0f / 30.0f : 1.0f / 60.0f;
    const bool infinite = avgMode == (int) ThirdOctaveBank::Averaging::infinite;
    const float alpha = averageCount < 1.0 ? 1.0f : 1.0f - std::exp (-frameDt / averagingTau (avgMode));
    averageCount += 1.0;

    auto& out = spectrumBuffer.getWriteSlot();
    out.sampleRate = fs;
    out.fftSize = size;
    out.numBins = bins;
    out.numTraces = traces;

    const float holdSeconds = ParamRefs::get (params.rtaHold);
    const float peakFall = kPeakReleaseDbPerSec * frameDt;

    for (int t = 0; t < traces; ++t)
    {
        const auto src = stereo ? (t == 0 ? SpectrumAnalyzer::Source::left : SpectrumAnalyzer::Source::right)
                                : (SpectrumAnalyzer::Source) juce::jlimit (0, 3, mode);
        analyzer.computePower (src, order, (SpectrumAnalyzer::Window) window, tempPower.data());

        auto& avg = avgPower[(size_t) t];
        auto& dst = out.traceDb[(size_t) t];
        for (int b = 0; b < bins; ++b)
        {
            if (infinite)
                avg[(size_t) b] += (tempPower[(size_t) b] - avg[(size_t) b]) / (float) averageCount;
            else
                avg[(size_t) b] += alpha * (tempPower[(size_t) b] - avg[(size_t) b]);
            dst[(size_t) b] = powerToDb (avg[(size_t) b]);
        }
    }

    // Peak-hold trace (max of the traces), hold then fall.
    for (int b = 0; b < bins; ++b)
    {
        float v = out.traceDb[0][(size_t) b];
        if (traces == 2) v = juce::jmax (v, out.traceDb[1][(size_t) b]);

        auto& p = peakPowerDb[(size_t) b];
        auto& timer = peakTimer[(size_t) b];
        if (v >= p) { p = v; timer = holdSeconds; }
        else if ((timer -= frameDt) <= 0.0f) p = juce::jmax (v, p - peakFall);
        out.peakDb[(size_t) b] = p;
    }

    // 1/3-octave bands
    for (int b = 0; b < kNumRtaBands; ++b)
    {
        const float level = rta.getBandLevelDb (b);
        out.rtaDb[(size_t) b] = level;
        out.rtaActive[(size_t) b] = rta.isBandActive (b);

        if (level >= rtaHold[(size_t) b] || holdSeconds <= 0.0f) { rtaHold[(size_t) b] = level; rtaHoldTimer[(size_t) b] = holdSeconds; }
        else if ((rtaHoldTimer[(size_t) b] -= frameDt) <= 0.0f) rtaHold[(size_t) b] = juce::jmax (level, rtaHold[(size_t) b] - peakFall);

        rtaMax[(size_t) b] = juce::jmax (rtaMax[(size_t) b], level);
        out.rtaHoldDb[(size_t) b] = rtaHold[(size_t) b];
        out.rtaMaxDb[(size_t) b] = rtaMax[(size_t) b];
    }

    spectrumBuffer.publish();
}

void AnalysisEngine::updateSpectrogramMapping (int order) noexcept
{
    sgOrder = order;
    const int size = 1 << order;
    const double binHz = fs / size;
    const double fMin = 20.0, fMax = juce::jmin (20000.0, fs * 0.5);
    const double ratio = std::log (fMax / fMin);

    for (int r = 0; r < kSpectrogramRows; ++r)
    {
        // Row r covers [lo, hi] on a log axis; row centre is f.
        const double f  = fMin * std::exp (ratio * (r + 0.5) / kSpectrogramRows);
        const double lo = fMin * std::exp (ratio * r / kSpectrogramRows);
        const double hi = fMin * std::exp (ratio * (r + 1.0) / kSpectrogramRows);
        rowBinLo[(size_t) r] = (int) std::ceil (lo / binHz);
        rowBinHi[(size_t) r] = juce::jmin (size / 2, (int) std::floor (hi / binHz));
        rowBinPos[(size_t) r] = (float) (f / binHz);
    }
}

void AnalysisEngine::computeSpectrogramColumn() noexcept
{
    const int order = juce::jmin (kMaxSpectrogramOrder,
                                  SpectrumAnalyzer::minOrder + juce::jlimit (0, SpectrumAnalyzer::numOrders - 1, ParamRefs::getInt (params.fftSize)));
    if (order != sgOrder)
        updateSpectrogramMapping (order);

    const int mode = ParamRefs::getInt (params.fftChannel);
    const auto src = mode == choice::stereo ? SpectrumAnalyzer::Source::mid : (SpectrumAnalyzer::Source) juce::jlimit (0, 3, mode);
    analyzer.computePower (src, order, (SpectrumAnalyzer::Window) ParamRefs::getInt (params.fftWindow), sgPower.data());

    auto* column = spectrogramFifo.beginWrite();
    if (column == nullptr)
        return; // GUI not consuming (editor closed): drop

    const int maxBin = (1 << order) / 2;
    for (int r = 0; r < kSpectrogramRows; ++r)
    {
        float p = 0.0f;
        const int lo = rowBinLo[(size_t) r], hi = rowBinHi[(size_t) r];
        if (hi >= lo)
        {
            for (int b = lo; b <= hi; ++b)
                p = juce::jmax (p, sgPower[(size_t) b]);
        }
        else
        {
            // Row narrower than a bin: interpolate between neighbouring bins.
            const float pos = rowBinPos[(size_t) r];
            const int b0 = juce::jlimit (0, maxBin, (int) pos);
            const int b1 = juce::jmin (maxBin, b0 + 1);
            const float frac = pos - (float) b0;
            p = sgPower[(size_t) b0] + frac * (sgPower[(size_t) b1] - sgPower[(size_t) b0]);
        }
        column[r] = spectrogramQuantise (powerToDb (p));
    }
    spectrogramFifo.endWrite();
}
} // namespace lumetra::dsp
