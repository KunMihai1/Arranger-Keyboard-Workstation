#include <JuceHeader.h>
#include "Audio/VoiceSync.h"

/*  The voice follows the song clock (spec 2026-12-11-voice-track, 4.3): in sync it plays at the clock's rate, a small
    error is won back by a little more or less speed (pitch kept), a stall is a jump. */
namespace VoiceSyncTestValues
{
    const juce::String testName     = "Voice sync";
    const juce::String testCategory = "Unit";

    const juce::String inSync      = "within 2 ms: the nominal rate, no seek";
    const juce::String behindFaster = "behind: a little faster; ahead: a little slower";
    const juce::String clamped     = "the nudge stops at its largest";
    const juce::String seeksFar    = "beyond 80 ms (either way): seek, at the nominal rate";

    constexpr double nominalRate   = 1.25;
    constexpr double at            = 10.0;
    constexpr double oneMs         = 0.001;
    constexpr double tenMs         = 0.010;
    constexpr double seventyMs     = 0.070;
    constexpr double ninetyMs      = 0.090;
    constexpr double tolerance     = 1.0e-12;
}

using namespace VoiceSyncTestValues;

class VoiceSyncTest : public juce::UnitTest
{
public:
    VoiceSyncTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        using namespace VoiceSyncFacts;

        beginTest (inSync);
        for (const double heard : { at - oneMs, at, at + oneMs })
        {
            const auto step = VoiceSync::step (at, heard, nominalRate);
            expect (! step.seek);
            expectWithinAbsoluteError (step.rate, nominalRate, tolerance);
        }

        beginTest (behindFaster);
        {
            const auto behind = VoiceSync::step (at, at - tenMs, nominalRate);
            const auto ahead  = VoiceSync::step (at, at + tenMs, nominalRate);
            expect (! behind.seek && ! ahead.seek);
            expectWithinAbsoluteError (behind.rate, nominalRate * (nominal + tenMs * nudgePerSecond), tolerance);
            expectWithinAbsoluteError (ahead.rate, nominalRate * (nominal - tenMs * nudgePerSecond), tolerance);
        }

        beginTest (clamped);
        {
            const auto behind = VoiceSync::step (at, at - seventyMs, nominalRate);
            const auto ahead  = VoiceSync::step (at, at + seventyMs, nominalRate);
            expectWithinAbsoluteError (behind.rate, nominalRate * (nominal + largestNudge), tolerance);
            expectWithinAbsoluteError (ahead.rate, nominalRate * (nominal - largestNudge), tolerance);
        }

        beginTest (seeksFar);
        for (const double heard : { at - ninetyMs, at + ninetyMs })
        {
            const auto step = VoiceSync::step (at, heard, nominalRate);
            expect (step.seek);
            expectWithinAbsoluteError (step.rate, nominalRate, tolerance);
        }
    }
};

static VoiceSyncTest voiceSyncTest;
