#pragma once

#include <JuceHeader.h>
#include <atomic>

/** One reading of the shared song clock. */
struct SongClockSnapshot
{
    bool         playing = false;
    juce::uint32 generation {};   ///< changes on every Start: the voice seeks to the new position
    double       songSeconds {};  ///< where the song was ...
    double       wallSeconds {};  ///< ... at this wall-clock time (SongClockShare::nowSeconds)
    double       rate {};         ///< song seconds per wall-clock second from then on

    /** Where the song is at this wall-clock time. */
    double songSecondsAt (double nowSeconds) const { return songSeconds + (nowSeconds - wallSeconds) * rate; }
};

/**
    The track player's position on the song, for the audio thread (spec 2026-12-11-voice-track, 4.1).

    One writer at a time (the player: start / stop on the message thread while its timer is stopped, update on its
    timer thread); any number of readers. A sequence lock over atomics: no lock, no allocation, a reader never waits
    for the writer (it retries a few times; tryRead then says it got nothing new).
*/
class SongClockShare
{
public:
    /** The wall clock both sides use (the player's timer and the audio callback). */
    static double nowSeconds()
    {
        return static_cast<double> (juce::Time::getHighResolutionTicks())
             / static_cast<double> (juce::Time::getHighResolutionTicksPerSecond());
    }

    void start (double songSeconds, double wallSeconds, double rate)
    {
        write (true, generationCount.load (std::memory_order_relaxed) + nextGeneration, songSeconds, wallSeconds, rate);
    }

    void update (double songSeconds, double wallSeconds, double rate)
    {
        write (true, generationCount.load (std::memory_order_relaxed), songSeconds, wallSeconds, rate);
    }

    void stop()
    {
        write (false, generationCount.load (std::memory_order_relaxed), songSecondsValue.load (std::memory_order_relaxed),
               wallSecondsValue.load (std::memory_order_relaxed), rateValue.load (std::memory_order_relaxed));
    }

    /** Lock-free; any thread. Leaves snapshot as it was and returns false when the writer was mid-write on every
        attempt (preempted there): the caller keeps its last good reading. */
    bool tryRead (SongClockSnapshot& snapshot) const
    {
        for (int attempt {}; attempt < readAttempts; ++attempt)
        {
            const auto before = sequence.load (std::memory_order_acquire);
            SongClockSnapshot reading;
            reading.playing     = playingValue.load (std::memory_order_relaxed);
            reading.generation  = generationCount.load (std::memory_order_relaxed);
            reading.songSeconds = songSecondsValue.load (std::memory_order_relaxed);
            reading.wallSeconds = wallSecondsValue.load (std::memory_order_relaxed);
            reading.rate        = rateValue.load (std::memory_order_relaxed);
            std::atomic_thread_fence (std::memory_order_acquire);
            if ((before & writingBit) == juce::uint32 {} && before == sequence.load (std::memory_order_relaxed))
            {
                snapshot = reading;
                return true;
            }
        }
        return false;
    }

    /** tryRead, for a reader with no earlier reading (tests, the message thread). */
    SongClockSnapshot read() const
    {
        SongClockSnapshot snapshot;
        tryRead (snapshot);
        return snapshot;
    }
private:
    static constexpr juce::uint32 nextGeneration = 1;
    static constexpr juce::uint32 writingBit     = 1;   // odd while a write is under way
    static constexpr juce::uint32 oneWrite       = 2;   // even again once it is done
    static constexpr int          readAttempts   = 8;

    void write (bool playing, juce::uint32 generation, double songSeconds, double wallSeconds, double rate)
    {
        const auto current = sequence.load (std::memory_order_relaxed);
        sequence.store (current + writingBit, std::memory_order_relaxed);
        std::atomic_thread_fence (std::memory_order_release);
        playingValue.store (playing, std::memory_order_relaxed);
        generationCount.store (generation, std::memory_order_relaxed);
        songSecondsValue.store (songSeconds, std::memory_order_relaxed);
        wallSecondsValue.store (wallSeconds, std::memory_order_relaxed);
        rateValue.store (rate, std::memory_order_relaxed);
        sequence.store (current + oneWrite, std::memory_order_release);
    }

    std::atomic<juce::uint32> sequence {};
    std::atomic<bool>         playingValue { false };
    std::atomic<juce::uint32> generationCount {};
    std::atomic<double>       songSecondsValue {};
    std::atomic<double>       wallSecondsValue {};
    std::atomic<double>       rateValue {};
};
