#include "VoiceAudio.h"

#include <vector>

namespace
{
    namespace Text
    {
        const juce::String cantRead = "can't read";
        const juce::String tooLong  = "too long";
        const juce::String empty    = "empty";
    }

    constexpr int  leftChannel    = 0;
    constexpr int  monoChannels   = 1;
    constexpr int  bufferStart    = 0;
    constexpr int  noWrapAround   = 0;   // past the input's end the interpolator reads silence
    constexpr bool useLeft        = true;
    constexpr bool useRight       = true;

    /** Mono -> the same signal on both sides. */
    juce::AudioBuffer<float> asStereo (juce::AudioBuffer<float> buffer)
    {
        if (buffer.getNumChannels() >= VoiceAudio::stereo)
            return buffer;
        juce::AudioBuffer<float> stereoBuffer (VoiceAudio::stereo, buffer.getNumSamples());
        for (int channelIndex {}; channelIndex < VoiceAudio::stereo; ++channelIndex)
            stereoBuffer.copyFrom (channelIndex, bufferStart, buffer, leftChannel, bufferStart, buffer.getNumSamples());
        return stereoBuffer;
    }
}

VoiceAudio::VoiceAudio (juce::AudioBuffer<float> samplesAtDeviceRate)
    : samples (asStereo (std::move (samplesAtDeviceRate)))
{
}

std::unique_ptr<VoiceAudio> VoiceAudio::decode (const juce::File& file, juce::AudioFormatManager& formats,
                                                double sampleRate, juce::String& error)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->sampleRate <= double {})
    {
        error = Text::cantRead;
        return nullptr;
    }
    if (reader->lengthInSamples <= juce::int64 {})
    {
        error = Text::empty;
        return nullptr;
    }
    if (static_cast<double> (reader->lengthInSamples) / reader->sampleRate > longestFileSeconds)
    {
        error = Text::tooLong;
        return nullptr;
    }

    const int sourceFrames = static_cast<int> (reader->lengthInSamples);
    const int sourceChannels = reader->numChannels > monoChannels ? stereo : monoChannels;
    juce::AudioBuffer<float> source (sourceChannels, sourceFrames);
    if (! reader->read (&source, bufferStart, sourceFrames, juce::int64 {}, useLeft, useRight))
    {
        error = Text::cantRead;
        return nullptr;
    }

    if (reader->sampleRate == sampleRate)
        return std::make_unique<VoiceAudio> (std::move (source));

    const double speedRatio = reader->sampleRate / sampleRate;   // input samples per output sample
    const int resampledFrames = static_cast<int> (std::ceil (sourceFrames / speedRatio));
    // The windowed sinc answers 100 input samples late (its base latency): its first outputs are dropped, so file
    // sample 0 stays at output sample 0 (otherwise the voice would trail the MIDI by 2.3 ms at 44.1 -> 48 kHz).
    const int latencyFrames = juce::roundToInt (juce::WindowedSincInterpolator::getBaseLatency() / speedRatio);
    std::vector<float> discarded (static_cast<size_t> (latencyFrames));
    juce::AudioBuffer<float> resampled (sourceChannels, resampledFrames);
    for (int channelIndex {}; channelIndex < sourceChannels; ++channelIndex)
    {
        juce::WindowedSincInterpolator interpolator;
        const auto* input = source.getReadPointer (channelIndex);
        const int used = interpolator.process (speedRatio, input, discarded.data(), latencyFrames, sourceFrames, noWrapAround);
        interpolator.process (speedRatio, input + used, resampled.getWritePointer (channelIndex),
                              resampledFrames, sourceFrames - used, noWrapAround);
    }
    return std::make_unique<VoiceAudio> (std::move (resampled));
}
