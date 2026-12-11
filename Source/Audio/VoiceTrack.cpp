#include "VoiceTrack.h"
#include "VoiceSync.h"

namespace
{
    constexpr int   leftChannel        = 0;
    constexpr int   rightChannel       = 1;
    constexpr int   oneSpareSample     = 1;     // a fractional input position can need one sample more
    constexpr float silent             = 0.0f;
    constexpr int   oneRetired         = 1;     // the retirement holds one replaced file at most
    constexpr double fastestPlayRate   = VoiceTrack::fastestRate * (VoiceSyncFacts::nominal + VoiceSyncFacts::largestNudge);
}

VoiceTrack::VoiceTrack() = default;

VoiceTrack::~VoiceTrack()
{
    delete pending.exchange (nullptr);
    delete retired.exchange (nullptr);
    delete current;
}

void VoiceTrack::prepare (double newSampleRate, int maximumBlockSize)
{
    if (newSampleRate != sampleRate)
    {
        // Decoded for the old rate it would play at the wrong speed and pitch until the reload arrives. The device
        // is stopped here (no callback runs), so freeing on this thread is safe.
        delete pending.exchange (nullptr);
        delete current;
        current = nullptr;
    }
    sampleRate = newSampleRate;
    largestBlock = juce::jmax (oneSpareSample, maximumBlockSize);
    stretcher.prepare (VoiceAudio::stereo, sampleRate, fastestRate);

    const int largestInput = static_cast<int> (std::ceil (largestBlock * fastestPlayRate)) + oneSpareSample;
    inputScratch.setSize (VoiceAudio::stereo, largestInput);
    outputScratch.setSize (VoiceAudio::stereo, largestBlock);
    seekScratch.setSize (VoiceAudio::stereo, stretcher.outputSeekLength (fastestRate) + oneSpareSample);

    smoothedGain.reset (sampleRate, gainRampSeconds);
    smoothedGain.setCurrentAndTargetValue (silent);
    needsSeek = true;
    prepared = true;
}

void VoiceTrack::setAudio (std::unique_ptr<VoiceAudio> audio)
{
    // One the audio thread never took is simply replaced (and freed here).
    std::unique_ptr<VoiceAudio> superseded (pending.exchange (audio.release(), std::memory_order_acq_rel));
}

int VoiceTrack::releaseRetired()
{
    std::unique_ptr<VoiceAudio> old (retired.exchange (nullptr, std::memory_order_acq_rel));
    return old != nullptr ? oneRetired : int {};
}

int VoiceTrack::retiredCount() const
{
    return retired.load (std::memory_order_acquire) != nullptr ? oneRetired : int {};
}

void VoiceTrack::setGain (float newGain) { gain.store (newGain, std::memory_order_relaxed); }

void VoiceTrack::adoptPendingAudio()
{
    if (retired.load (std::memory_order_acquire) != nullptr)
        return;   // the last one is not freed yet: take the new one at a later block
    auto* incoming = pending.exchange (nullptr, std::memory_order_acq_rel);
    if (incoming == nullptr)
        return;
    retired.store (current, std::memory_order_release);
    current = incoming;
    needsSeek = true;
}

double VoiceTrack::heardSeconds() const
{
    return (inputPosition - stretcher.inputLatency() - nominalRate * stretcher.outputLatency()) / sampleRate;
}

void VoiceTrack::readInput (juce::AudioBuffer<float>& destination, juce::int64 from, int count) const
{
    const juce::int64 frames = current != nullptr ? current->numFrames() : juce::int64 {};
    for (int channelIndex {}; channelIndex < VoiceAudio::stereo; ++channelIndex)
    {
        auto* samples = destination.getWritePointer (channelIndex);
        const auto firstInside = juce::jlimit (juce::int64 {}, static_cast<juce::int64> (count), -from);
        const auto pastInside  = juce::jlimit (firstInside, static_cast<juce::int64> (count), frames - from);
        juce::FloatVectorOperations::clear (samples, static_cast<int> (firstInside));
        if (pastInside > firstInside)
            juce::FloatVectorOperations::copy (samples + firstInside, current->channel (channelIndex) + (from + firstInside),
                                               static_cast<int> (pastInside - firstInside));
        juce::FloatVectorOperations::clear (samples + pastInside, static_cast<int> (count - pastInside));
    }
}

void VoiceTrack::seekTo (double songSeconds, double rate)
{
    const int length = stretcher.outputSeekLength (rate);
    const auto start = static_cast<juce::int64> (std::floor (songSeconds * sampleRate));
    readInput (seekScratch, start, length);
    const float* inputs[] = { seekScratch.getReadPointer (leftChannel), seekScratch.getReadPointer (rightChannel) };
    stretcher.outputSeek (inputs, length);
    inputPosition = static_cast<double> (start + length);
}

void VoiceTrack::render (float* const* output, int numOutputChannels, int numSamples, const SongClockSnapshot& clock, double nowSeconds)
{
    if (! prepared || numSamples <= int {})
        return;

    adoptPendingAudio();
    const bool hasAudio = current != nullptr && current->numFrames() > int {};
    const bool shouldPlay = clock.playing && hasAudio;
    smoothedGain.setTargetValue (shouldPlay ? gain.load (std::memory_order_relaxed) : silent);

    if (! shouldPlay && ! smoothedGain.isSmoothing() && smoothedGain.getCurrentValue() == silent)
    {
        needsSeek = true;   // stopped and faded out: the next Start seeks
        return;
    }

    if (shouldPlay)
    {
        const double expected = clock.songSecondsAt (nowSeconds);
        nominalRate = juce::jlimit (slowestRate, fastestRate, clock.rate);
        bool jump = needsSeek || clock.generation != seenGeneration;
        if (! jump)
        {
            const auto step = VoiceSync::step (expected, heardSeconds(), nominalRate);
            jump = step.seek;
            playRate = step.rate;
        }

        if (jump && smoothedGain.getCurrentValue() > silent)
        {
            smoothedGain.setTargetValue (silent);   // heard: fade out where it is first, jump at a later block
        }
        else if (jump)
        {
            seekTo (expected, nominalRate);   // silent (or faded out): jump, then the level ramps up from silence
            seenGeneration = clock.generation;
            needsSeek = false;
            playRate = nominalRate;
        }
    }
    // Not playing: the fade-out goes on at the last rate.

    for (int startSample {}; startSample < numSamples; startSample += largestBlock)
        renderChunk (output, numOutputChannels, startSample, juce::jmin (largestBlock, numSamples - startSample));
}

void VoiceTrack::renderChunk (float* const* output, int numOutputChannels, int startSample, int numSamples)
{
    const double inputEnd = inputPosition + numSamples * playRate;
    const auto first = static_cast<juce::int64> (std::floor (inputPosition));
    const int inputCount = static_cast<int> (static_cast<juce::int64> (std::floor (inputEnd)) - first);
    readInput (inputScratch, first, inputCount);
    inputPosition = inputEnd;

    const float* inputs[] = { inputScratch.getReadPointer (leftChannel), inputScratch.getReadPointer (rightChannel) };
    float* outputs[] = { outputScratch.getWritePointer (leftChannel), outputScratch.getWritePointer (rightChannel) };
    stretcher.process (inputs, inputCount, outputs, numSamples);

    float* left  = numOutputChannels > leftChannel ? output[leftChannel] : nullptr;
    float* right = numOutputChannels > rightChannel ? output[rightChannel] : nullptr;
    for (int sampleIndex {}; sampleIndex < numSamples; ++sampleIndex)
    {
        const float level = smoothedGain.getNextValue();
        if (left != nullptr)
            left[startSample + sampleIndex] += outputs[leftChannel][sampleIndex] * level;
        if (right != nullptr)
            right[startSample + sampleIndex] += outputs[rightChannel][sampleIndex] * level;
    }
}
