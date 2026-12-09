#pragma once
/*
    LockFree.h
    ----------
    Lock-free single-producer / single-consumer building blocks.

      MultiChannelFifo   audio thread  -> analysis thread (juce::AbstractFifo)
      ItemFifo<T>        analysis      -> GUI / GL thread (gonio points, columns)
      TripleBuffer<T>    analysis      -> GUI  ("latest snapshot wins")

    None of the producer/consumer calls allocate or lock. Sizes are fixed by
    prepare()/constructors, which must not run concurrently with push/pull.
*/
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <vector>

namespace lumetra::dsp
{
//==============================================================================
class MultiChannelFifo
{
public:
    void prepare (int numChannels, int capacityFrames)
    {
        buffer.setSize (juce::jmax (1, numChannels), capacityFrames, false, true, false);
        fifo.setTotalSize (capacityFrames);
        fifo.reset();
        channels = juce::jmax (1, numChannels);
    }

    void reset() noexcept { fifo.reset(); }

    /** Audio thread. Frames that don't fit are dropped (and counted). */
    void push (const float* const* data, int numChannels, int numFrames) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (numFrames, s1, n1, s2, n2);
        const int used = juce::jmin (numChannels, channels);

        for (int ch = 0; ch < channels; ++ch)
        {
            if (ch < used)
            {
                if (n1 > 0) buffer.copyFrom (ch, s1, data[ch], n1);
                if (n2 > 0) buffer.copyFrom (ch, s2, data[ch] + n1, n2);
            }
            else
            {
                if (n1 > 0) buffer.clear (ch, s1, n1);
                if (n2 > 0) buffer.clear (ch, s2, n2);
            }
        }
        fifo.finishedWrite (n1 + n2);

        if (n1 + n2 < numFrames)
            dropped.fetch_add ((uint64_t) (numFrames - n1 - n2), std::memory_order_relaxed);
    }

    /** Analysis thread. Returns the number of frames copied into dest. */
    int pull (juce::AudioBuffer<float>& dest, int maxFrames) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (juce::jmin (maxFrames, dest.getNumSamples()), s1, n1, s2, n2);
        for (int ch = 0; ch < juce::jmin (channels, dest.getNumChannels()); ++ch)
        {
            if (n1 > 0) dest.copyFrom (ch, 0, buffer, ch, s1, n1);
            if (n2 > 0) dest.copyFrom (ch, n1, buffer, ch, s2, n2);
        }
        fifo.finishedRead (n1 + n2);
        return n1 + n2;
    }

    int getNumReady() const noexcept { return fifo.getNumReady(); }
    int getNumChannels() const noexcept { return channels; }
    uint64_t getDroppedFrames() const noexcept { return dropped.load (std::memory_order_relaxed); }

private:
    juce::AbstractFifo fifo { 1 };
    juce::AudioBuffer<float> buffer;
    int channels = 1;
    std::atomic<uint64_t> dropped { 0 };
};

//==============================================================================
/** Fixed-capacity FIFO of trivially copyable items of fixed `itemSize` elements. */
template <typename T>
class ItemFifo
{
public:
    ItemFifo (int capacityItems, int elementsPerItem)
        : fifo (capacityItems), itemSize (elementsPerItem), storage ((size_t) (capacityItems * elementsPerItem))
    {
    }

    int getItemSize() const noexcept { return itemSize; }

    /** Producer: returns a pointer to write one item into, or nullptr if full. */
    T* beginWrite() noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (1, s1, n1, s2, n2);
        return n1 > 0 ? storage.data() + (size_t) s1 * (size_t) itemSize : nullptr;
    }
    void endWrite() noexcept { fifo.finishedWrite (1); }

    /** Consumer: pointer to the oldest item, or nullptr if empty. */
    const T* beginRead() noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (1, s1, n1, s2, n2);
        return n1 > 0 ? storage.data() + (size_t) s1 * (size_t) itemSize : nullptr;
    }
    void endRead() noexcept { fifo.finishedRead (1); }

    int getNumReady() const noexcept { return fifo.getNumReady(); }

    /** Consumer side only: discard everything queued. */
    void discardAll() noexcept { fifo.finishedRead (fifo.getNumReady()); }

private:
    juce::AbstractFifo fifo;
    int itemSize;
    std::vector<T> storage;
};

//==============================================================================
/** Wait-free triple buffer. The writer always has a private slot; publish()
    swaps it with the shared one; the reader picks up the newest published slot. */
template <typename T>
class TripleBuffer
{
public:
    template <typename Fn>
    void forEachSlot (Fn&& fn) { for (auto& b : buffers) fn (b); } // setup only

    T& getWriteSlot() noexcept { return buffers[(size_t) back]; }

    void publish() noexcept
    {
        back = middle.exchange (back | freshBit, std::memory_order_acq_rel) & indexMask;
    }

    /** Reader: returns true if a newer snapshot became available. */
    bool fetch() noexcept
    {
        if ((middle.load (std::memory_order_relaxed) & freshBit) == 0)
            return false;
        front = middle.exchange (front, std::memory_order_acq_rel) & indexMask;
        return true;
    }

    const T& read() const noexcept { return buffers[(size_t) front]; }

private:
    static constexpr int freshBit = 4, indexMask = 3;
    std::array<T, 3> buffers {};
    int back = 0, front = 1;
    std::atomic<int> middle { 2 };
};
} // namespace lumetra::dsp
