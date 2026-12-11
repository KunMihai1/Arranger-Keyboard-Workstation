#pragma once

#include <JuceHeader.h>

/** How far the voice may drift from the song clock, and how it gets back (spec 2026-12-11-voice-track, 4.3). */
namespace VoiceSyncFacts
{
    constexpr double inSyncSeconds     = 0.002;   // closer than this: play at the nominal rate
    constexpr double seekBeyondSeconds = 0.080;   // farther than this (a stall, a late load): jump, don't chase
    // A tempo change reaches the voice one stretcher output latency (90 ms) late, which leaves it behind by
    // latency x the rate change (22 ms for +25 %). At 0.5 % (the spec's first guess) that takes 4.4 s to win back;
    // at 2 / s, up to 5 %, the error halves about every 0.35 s. Time only: the stretcher keeps the pitch.
    constexpr double largestNudge      = 0.05;
    constexpr double nudgePerSecond    = 2.0;     // rate change per second of error, before the clamp
    constexpr double nominal           = 1.0;
}

/** What the voice does this block. */
struct VoiceSyncStep
{
    bool   seek = false;   ///< jump to the expected position
    double rate {};        ///< song seconds per output second to play at
};

namespace VoiceSync
{
    /** expected: where the song clock is; heard: where the voice is (both in song seconds). Pure. */
    inline VoiceSyncStep step (double expectedSeconds, double heardSeconds, double nominalRate)
    {
        using namespace VoiceSyncFacts;
        const double error = expectedSeconds - heardSeconds;   // > 0: the voice is behind, play faster
        if (std::abs (error) > seekBeyondSeconds)
            return { true, nominalRate };
        if (std::abs (error) <= inSyncSeconds)
            return { false, nominalRate };
        const double nudge = juce::jlimit (-largestNudge, largestNudge, error * nudgePerSecond);
        return { false, nominalRate * (nominal + nudge) };
    }
}
