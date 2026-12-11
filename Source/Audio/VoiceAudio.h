#pragma once

#include <JuceHeader.h>
#include <memory>

/**
    A voice part's whole audio file, decoded into memory at the device's sample rate (spec 2026-12-11-voice-track,
    3.3): the audio thread reads plain floats from it, with no lock, no I/O and no resampling. Always stereo (a mono
    file plays on both sides). Built on a loader thread, freed on the message thread (VoiceTrack's retirement).
*/
class VoiceAudio
{
public:
    static constexpr int    stereo              = 2;
    static constexpr double longestFileSeconds  = 1200.0;   // 20 minutes, ~460 MB at 48 kHz: anything longer is not a song

    /** No audio: the part plays nothing. */
    VoiceAudio() = default;
    /** Takes samples already at the device rate (tests; a mono buffer is copied to both sides). */
    explicit VoiceAudio (juce::AudioBuffer<float> samplesAtDeviceRate);

    int numFrames() const { return samples.getNumSamples(); }
    const float* channel (int channelIndex) const { return samples.getReadPointer (channelIndex); }

    /** Reads and decodes the whole file, converted to sampleRate (windowed sinc). Null with a reason on failure.
        Slow (seconds for a song on a network path): loader threads only. */
    static std::unique_ptr<VoiceAudio> decode (const juce::File& file, juce::AudioFormatManager& formats,
                                               double sampleRate, juce::String& error);

private:
    juce::AudioBuffer<float> samples;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceAudio)
};
