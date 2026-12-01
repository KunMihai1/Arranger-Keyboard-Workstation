#pragma once

#include <JuceHeader.h>

/** Keeps replaced synthesiser sounds alive until nothing plays them any more, so their samples are freed off the audio
    thread (spec 2026-12-01-sfz-switch-free-off-audio-thread).

    A sound owns every sample of its instrument. Each voice playing it holds a reference, so whoever drops the last one
    frees it: the audio thread when a voice ends, or a synth's clearSounds() inside the lock the audio callback waits
    on. Retire a sound (take a reference) before removing it from its synth; releaseUnused(), called off the audio
    thread, frees the ones this list alone still holds. Thread-safe; the audio thread never touches it. */
class SoundRetirement
{
public:
    ~SoundRetirement() { releaseUnused(); }

    void retire (const juce::SynthesiserSound::Ptr& sound)
    {
        if (sound == nullptr)
            return;
        const juce::ScopedLock lock (guard);
        retired.add (sound);
    }

    /** Frees every retired sound nothing else references; returns how many. Never call it from the audio thread. */
    int releaseUnused()
    {
        constexpr int onlyThisListHoldsIt = 1;
        juce::ReferenceCountedArray<juce::SynthesiserSound> unused;   // freed after the lock is released
        {
            const juce::ScopedLock lock (guard);
            for (int soundIndex = retired.size(); --soundIndex >= int {};)
                if (retired.getObjectPointerUnchecked (soundIndex)->getReferenceCount() == onlyThisListHoldsIt)
                    unused.add (retired.removeAndReturn (soundIndex));
        }
        return unused.size();
    }

    int size() const
    {
        const juce::ScopedLock lock (guard);
        return retired.size();
    }

private:
    juce::CriticalSection guard;
    juce::ReferenceCountedArray<juce::SynthesiserSound> retired;
};
