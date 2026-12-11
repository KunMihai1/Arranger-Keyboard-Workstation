#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <memory>
#include "VoiceAudio.h"
#include "VoiceStretcher.h"
#include "Playback/SongClockShare.h"

namespace VoiceTrackDefaults
{
    constexpr float  fullGain   = 1.0f;
    constexpr double sampleRate = 44100.0;   // until the device reports its own
    constexpr double unityRate  = 1.0;
}

/**
    One voice part playing in the audio callback, locked to the track player's song clock (spec
    2026-12-11-voice-track, 4.3): it seeks to the clock on every Start, then plays through the stretcher at the clock's
    rate (pitch kept), nudged a little faster or slower to stay in sync, with a 10 ms ramp on every level change.

    Threads: prepare / setAudio / releaseRetired / setGain off the audio thread; render on the audio thread, where it
    never allocates, frees, locks or touches a file. A replaced VoiceAudio is handed back through a one-slot
    retirement the message thread empties (AudioHandler's timer), as SoundRetirement does for SFZ sounds.
*/
class VoiceTrack
{
public:
    static constexpr double slowestRate     = 0.25;
    static constexpr double fastestRate     = 4.0;
    static constexpr double gainRampSeconds = 0.01;

    VoiceTrack();
    ~VoiceTrack();

    /** The device is about to start (allocation allowed): sizes every buffer for blocks up to maximumBlockSize. */
    void prepare (double sampleRate, int maximumBlockSize);
    /** The audio to play from now on (an empty VoiceAudio = nothing); the audio thread takes it at its next block. */
    void setAudio (std::unique_ptr<VoiceAudio> audio);
    /** Frees the audio the audio thread replaced; returns how many. Never on the audio thread. */
    int releaseRetired();
    int retiredCount() const;
    /** Fader x MUTE, 0..1; any thread. */
    void setGain (float newGain);

    /** Adds this block of the voice to the output. clock: the song clock read once for the block; nowSeconds: the
        wall clock (SongClockShare::nowSeconds) at the block. */
    void render (float* const* output, int numOutputChannels, int numSamples, const SongClockSnapshot& clock, double nowSeconds);

    /** Where the voice heard at the start of the next block is, in song seconds (tests). */
    double heardSeconds() const;
    /** The input buffer's storage (tests: it never moves once prepared). */
    const float* inputStorage() const { return inputScratch.getReadPointer (int {}); }

private:
    void adoptPendingAudio();
    void seekTo (double songSeconds, double rate);
    /** count samples of the voice from sample `from` (silence outside the file) into destination. */
    void readInput (juce::AudioBuffer<float>& destination, juce::int64 from, int count) const;
    void renderChunk (float* const* output, int numOutputChannels, int startSample, int numSamples);

    VoiceStretcher stretcher;
    std::atomic<VoiceAudio*> pending { nullptr };   // set off the audio thread, taken by it
    std::atomic<VoiceAudio*> retired { nullptr };   // set by the audio thread, freed off it
    VoiceAudio* current = nullptr;                  // the audio thread's
    std::atomic<float> gain { VoiceTrackDefaults::fullGain };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedGain;

    juce::AudioBuffer<float> inputScratch, outputScratch, seekScratch;
    double sampleRate = VoiceTrackDefaults::sampleRate;
    int    largestBlock {};
    bool   prepared = false;

    double       inputPosition {};                     // the next file sample the stretcher is fed
    double       nominalRate = VoiceTrackDefaults::unityRate;
    double       playRate    = VoiceTrackDefaults::unityRate;
    juce::uint32 seenGeneration {};
    bool         needsSeek = true;

    JUCE_DECLARE_NON_COPYABLE (VoiceTrack)
};
