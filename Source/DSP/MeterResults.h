#pragma once
/*
    MeterResults.h
    --------------
    Plain data published by the analysis thread and read by the GUI.
    All containers are pre-sized once; snapshots are copied through
    TripleBuffers, history through an array of atomics.
*/
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>
#include <cmath>
#include <algorithm>

namespace lumetra::dsp
{
constexpr int kMaxChannels = 12;            // up to 7.1.4
constexpr int kNumRtaBands = 31;
constexpr int kSpectrogramRows = 512;       // log-frequency rows (texture height)
constexpr int kSpectrogramColumns = 1024;   // time columns (texture width)
constexpr int kGonioBlock = 256;            // points per gonio FIFO item
constexpr float kSilenceDb = -200.0f;

inline float gainToDb (float g) noexcept     { return g > 1.0e-10f ? 20.0f * std::log10 (g) : kSilenceDb; }
inline float powerToDb (float p) noexcept    { return p > 1.0e-20f ? 10.0f * std::log10 (p) : kSilenceDb; }

/** Spectrogram magnitudes are stored as 8-bit absolute dB: -160 dB .. +20 dB. */
inline uint8_t spectrogramQuantise (float db) noexcept
{
    const float q = (db + 160.0f) * (255.0f / 180.0f);
    return (uint8_t) (q <= 0.0f ? 0 : q >= 255.0f ? 255 : (int) (q + 0.5f));
}
inline float spectrogramDequantise (uint8_t q) noexcept { return (float) q * (180.0f / 255.0f) - 160.0f; }

struct ChannelLevels
{
    float peakDb = kSilenceDb, peakHoldDb = kSilenceDb, peakMaxDb = kSilenceDb;
    float truePeakDb = kSilenceDb, truePeakHoldDb = kSilenceDb, truePeakMaxDb = kSilenceDb;
    float rmsDb = kSilenceDb, rmsMaxDb = kSilenceDb;
};

struct MeterSnapshot
{
    bool active = false;          // metering power
    bool integrating = false;     // integrated / LRA / maxima are accumulating
    bool hostPlaying = false;
    bool paused = false;
    bool receivingAudio = false;  // real audio arrived within the last 0.5 s
    int numChannels = 2;
    double sampleRate = 48000.0;
    uint64_t droppedFrames = 0;

    std::array<ChannelLevels, kMaxChannels> channels {};

    // Loudness (LUFS / LU / dBTP). <= -100 means "no value yet".
    float momentary = kSilenceDb, momentaryMax = kSilenceDb;
    float shortTerm = kSilenceDb, shortTermMax = kSilenceDb;
    float integrated = kSilenceDb;
    float lra = 0.0f, plr = kSilenceDb, psr = kSilenceDb;
    float truePeakMax = kSilenceDb;
    double integrationSeconds = 0.0;
    float speechRatio = 0.0f;

    // VU (linear deflection, sine-peak calibrated), L and R
    std::array<float, 2> vuLevel {}, vuMax {};
    std::array<uint32_t, 2> clipCount {};

    // Stereo image
    float correlation = 0.0f;  // -1 .. +1
    float balance = 0.0f;      // -1 (left) .. +1 (right), energy based
};

struct SpectrumSnapshot
{
    double sampleRate = 48000.0;
    int fftSize = 8192;
    int numBins = 0;
    int numTraces = 1;  // 2 in Stereo mode (L, R)
    std::array<std::vector<float>, 2> traceDb;
    std::vector<float> peakDb;

    std::array<float, kNumRtaBands> rtaDb {}, rtaHoldDb {}, rtaMaxDb {};
    std::array<bool, kNumRtaBands> rtaActive {};
};

/** Stereo history: power balance (dB, > 0 = right louder) and phase correlation,
    one point per 50 ms (20 Hz), 10 minutes deep. NaN marks silent slices.
    Written by the analysis thread, readable from any thread. */
class StereoHistory
{
public:
    static constexpr int capacity = 12000;
    static constexpr double pointsPerSecond = 20.0;

    void reset() noexcept
    {
        total.store (0, std::memory_order_release);
        generation.fetch_add (1, std::memory_order_acq_rel);
    }

    void push (float balanceDb, float correlation) noexcept
    {
        const auto t = total.load (std::memory_order_relaxed);
        const auto i = (size_t) (t % capacity);
        balance[i].store (balanceDb, std::memory_order_relaxed);
        corr[i].store (correlation, std::memory_order_relaxed);
        total.store (t + 1, std::memory_order_release);
    }

    int64_t getTotal() const noexcept       { return total.load (std::memory_order_acquire); }
    int64_t getOldest() const noexcept      { return std::max<int64_t> (0, getTotal() - capacity + 1); }
    uint32_t getGeneration() const noexcept { return generation.load (std::memory_order_acquire); }
    float getBalance (int64_t index) const noexcept     { return balance[(size_t) (index % capacity)].load (std::memory_order_relaxed); }
    float getCorrelation (int64_t index) const noexcept { return corr[(size_t) (index % capacity)].load (std::memory_order_relaxed); }

private:
    std::array<std::atomic<float>, capacity> balance {}, corr {};
    std::atomic<int64_t> total { 0 };
    std::atomic<uint32_t> generation { 0 };
};

/** 10 Hz loudness history (M and S), 60 minutes deep, readable from any thread. */
class LoudnessHistory
{
public:
    static constexpr int capacity = 36000;

    void reset() noexcept
    {
        total.store (0, std::memory_order_release);
        generation.fetch_add (1, std::memory_order_acq_rel);
    }

    /** Analysis thread only. */
    void push (float momentary, float shortTerm) noexcept
    {
        const auto t = total.load (std::memory_order_relaxed);
        const auto i = (size_t) (t % capacity);
        m[i].store (momentary, std::memory_order_relaxed);
        s[i].store (shortTerm, std::memory_order_relaxed);
        total.store (t + 1, std::memory_order_release);
    }

    int64_t getTotal() const noexcept     { return total.load (std::memory_order_acquire); }
    int64_t getOldest() const noexcept    { return std::max<int64_t> (0, getTotal() - capacity + 1); }
    uint32_t getGeneration() const noexcept { return generation.load (std::memory_order_acquire); }

    float getMomentary (int64_t index) const noexcept { return m[(size_t) (index % capacity)].load (std::memory_order_relaxed); }
    float getShortTerm (int64_t index) const noexcept { return s[(size_t) (index % capacity)].load (std::memory_order_relaxed); }

private:
    std::array<std::atomic<float>, capacity> m {}, s {};
    std::atomic<int64_t> total { 0 };
    std::atomic<uint32_t> generation { 0 };
};
} // namespace lumetra::dsp
