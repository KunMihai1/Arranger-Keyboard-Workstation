#include <JuceHeader.h>
#include "Audio/VoiceTrack.h"

/*  The voice track on the audio side, offline (spec 2026-12-11-voice-track, 4.3 and section 6): driven block by block
    with a song clock as the player publishes it, no device. The voice starts where the clock is, keeps its pitch
    when the tempo is faster, follows a tempo change back into sync, ramps every level change, never moves its buffers
    and never frees the audio it replaces. */
namespace VoiceTrackTestValues
{
    const juce::String testName     = "Voice track (audio side)";
    const juce::String testCategory = "Unit";

    const juce::String startsOnTheClock = "at rate 1 the voice is heard exactly where the clock is";
    const juce::String pitchKept        = "at rate 1.25 a 440 Hz voice stays at 440 Hz (within 5 cents)";
    const juce::String lengthScaled     = "at rate 1.25 a 4 s phrase lasts 3.2 s";
    const juce::String followsTempo     = "after a tempo change while playing the voice is back in sync within 0.5 s";
    const juce::String muteRamps        = "MUTE: silent once the 10 ms ramp is over";
    const juce::String stopFades        = "Stop: silent within 10 ms, and stays silent";
    const juce::String keepsStorage     = "its buffers never move once prepared, whatever the rate or block size";
    const juce::String retiresOldAudio  = "a replaced voice is kept until the message thread frees it, never freed in the callback";
    const juce::String noAudioSilent    = "with no audio it adds nothing";
    const juce::String heardInSync      = "after a tempo change the voice is heard on the clock (a phrase starts when the clock reaches it)";
    const juce::String rateChangeDrops  = "a new device rate drops the audio decoded for the old one (it would play at the wrong speed)";
    const juce::String restartNoClick   = "Start again while the voice is heard: it fades out before it jumps, no click";
    const juce::String decodeOnTime     = "a 44.1 kHz file decoded for 48 kHz keeps its timing (the resampler's latency removed)";
    const juce::String decodeFolder     = "voice-decode-test";
    const juce::String decodeFileName   = "click.wav";
    constexpr double fileRate        = 44100.0;
    constexpr double otherDeviceRate = 44100.0;
    constexpr int    bitsPerSample   = 16;
    constexpr int    clickFrame      = 44100;     // 1 s into the file
    constexpr int    decodeSeconds   = 2;
    constexpr float  clickLevel      = 0.9f;
    constexpr double clickSecond     = 1.0;
    constexpr int    oneSample       = 1;
    constexpr float  smoothStep      = 0.06f;     // a 440 Hz tone at 0.5 moves 0.029 per sample at 48 kHz
    constexpr double restartAfter    = 1.003;     // mid-cycle, so a jump to the start would step
    constexpr double sampleRate     = 48000.0;
    constexpr int    blockSize      = 512;
    constexpr int    smallPrepared  = 256;
    constexpr int    largeBlock     = 1024;
    constexpr int    stereo         = 2;
    constexpr int    leftChannel    = 0;
    constexpr double toneHz         = 440.0;
    constexpr float  toneLevel      = 0.5f;
    constexpr double fileSeconds    = 10.0;
    constexpr double phraseStart    = 2.0;
    constexpr double phraseEnd      = 6.0;
    constexpr double fasterRate     = 1.25;
    constexpr double slowerRate     = 0.8;
    constexpr double unityRate      = 1.0;
    constexpr float  heardLevel     = 0.05f;
    constexpr double onsetTolerance = 0.002;    // seconds
    constexpr double edgeTolerance  = 0.06;     // seconds: half the stretcher's 120 ms window at rate != 1
    constexpr double centsPerOctave = 1200.0;
    constexpr double centsTolerance = 5.0;
    constexpr double measureFrom    = 1.0;
    constexpr double measureTo      = 3.0;
    constexpr double renderSeconds  = 6.0;
    constexpr double shortRender    = 4.0;
    constexpr double changeAt       = 1.0;
    constexpr double settleSeconds  = 0.5;
    constexpr double inSyncSeconds  = 0.020;
    constexpr int    rampSamples    = 480;      // 10 ms at 48 kHz
    constexpr int    halfRamp       = 240;
    constexpr size_t previousSample = 1;
    constexpr float  muted          = 0.0f;
    constexpr float  full           = 1.0f;
    constexpr int    manyBlocks     = 200;
    constexpr juce::uint32 firstStart = 1;
    constexpr int    noneRetired    = 0;
    constexpr int    oneRetired     = 1;
    constexpr int    halfCycles     = 2;        // zero crossings per cycle
}

using namespace VoiceTrackTestValues;

namespace
{
    /** A stereo file: silence, a 440 Hz tone from `from` to `to` seconds, silence. */
    std::unique_ptr<VoiceAudio> toneFile (double from, double to)
    {
        const int frames = static_cast<int> (fileSeconds * sampleRate);
        juce::AudioBuffer<float> samples (stereo, frames);
        samples.clear();
        for (int frame = static_cast<int> (from * sampleRate); frame < static_cast<int> (to * sampleRate); ++frame)
            for (int channel {}; channel < stereo; ++channel)
                samples.setSample (channel, frame, toneLevel * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * toneHz * frame / sampleRate)));
        return std::make_unique<VoiceAudio> (std::move (samples));
    }

    SongClockSnapshot playingClock (double rate)
    {
        SongClockSnapshot clock;
        clock.playing = true;
        clock.generation = firstStart;
        clock.rate = rate;
        return clock;
    }

    /** Renders `seconds` of output with the clock as given (wall time 0 = the clock's wall time). */
    std::vector<float> renderLeft (VoiceTrack& track, const SongClockSnapshot& clock, double fromSeconds, double seconds, int block = blockSize)
    {
        std::vector<float> left;
        juce::AudioBuffer<float> output (stereo, block);
        const int blocks = static_cast<int> (seconds * sampleRate) / block;
        for (int blockIndex {}; blockIndex < blocks; ++blockIndex)
        {
            output.clear();
            const double now = fromSeconds + blockIndex * block / sampleRate;
            track.render (output.getArrayOfWritePointers(), stereo, block, clock, now);
            left.insert (left.end(), output.getReadPointer (leftChannel), output.getReadPointer (leftChannel) + block);
        }
        return left;
    }

    int firstHeard (const std::vector<float>& samples)
    {
        for (size_t index {}; index < samples.size(); ++index)
            if (std::abs (samples[index]) > heardLevel)
                return static_cast<int> (index);
        return static_cast<int> (samples.size());
    }

    int lastHeard (const std::vector<float>& samples)
    {
        for (size_t index = samples.size(); index-- > size_t {};)
            if (std::abs (samples[index]) > heardLevel)
                return static_cast<int> (index);
        return int {};
    }

    float loudest (const std::vector<float>& samples, int from, int to)
    {
        float peak {};
        for (int index = from; index < to; ++index)
            peak = std::max (peak, std::abs (samples[static_cast<size_t> (index)]));
        return peak;
    }
}

class VoiceTrackTest : public juce::UnitTest
{
public:
    VoiceTrackTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        beginTest (startsOnTheClock);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (toneFile (phraseStart, fileSeconds));
            const auto left = renderLeft (track, playingClock (unityRate), double {}, shortRender);
            expectWithinAbsoluteError (firstHeard (left) / sampleRate, phraseStart, onsetTolerance);
        }

        beginTest (pitchKept);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (toneFile (double {}, fileSeconds));
            // Rendered in whole blocks: past the window, and the window never reads beyond what was rendered.
            const auto left = renderLeft (track, playingClock (fasterRate), double {}, shortRender);
            int crossings {};
            const auto from = static_cast<size_t> (measureFrom * sampleRate);
            const auto to = std::min (static_cast<size_t> (measureTo * sampleRate), left.size());
            expectEquals (to, static_cast<size_t> (measureTo * sampleRate));
            for (size_t index = from + previousSample; index < to; ++index)
                if ((left[index - previousSample] < float {}) != (left[index] < float {}))
                    ++crossings;
            const double measuredHz = crossings / static_cast<double> (halfCycles) / (measureTo - measureFrom);
            expectWithinAbsoluteError (centsPerOctave * std::log2 (measuredHz / toneHz), double {}, centsTolerance);
        }

        beginTest (lengthScaled);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (toneFile (phraseStart, phraseEnd));
            const auto left = renderLeft (track, playingClock (fasterRate), double {}, renderSeconds);
            expectWithinAbsoluteError (firstHeard (left) / sampleRate, phraseStart / fasterRate, edgeTolerance);
            expectWithinAbsoluteError (lastHeard (left) / sampleRate, phraseEnd / fasterRate, edgeTolerance);
        }

        beginTest (followsTempo);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (toneFile (double {}, fileSeconds));
            renderLeft (track, playingClock (unityRate), double {}, changeAt);
            auto faster = playingClock (fasterRate);   // the player publishes the new rate from the song time it had
            faster.songSeconds = changeAt;
            faster.wallSeconds = changeAt;
            const auto rendered = renderLeft (track, faster, changeAt, settleSeconds);
            const double now = changeAt + rendered.size() / sampleRate;   // whole blocks: where the voice has really got to
            expectLessThan (std::abs (faster.songSecondsAt (now) - track.heardSeconds()), inSyncSeconds);
        }

        beginTest (muteRamps);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (toneFile (double {}, fileSeconds));
            renderLeft (track, playingClock (unityRate), double {}, changeAt);
            track.setGain (muted);
            const auto left = renderLeft (track, playingClock (unityRate), changeAt, changeAt);
            expectGreaterThan (loudest (left, int {}, halfRamp), heardLevel);   // a ramp, not a cut
            expectEquals (loudest (left, rampSamples, static_cast<int> (left.size())), muted);
            track.setGain (full);
        }

        beginTest (stopFades);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (toneFile (double {}, fileSeconds));
            renderLeft (track, playingClock (unityRate), double {}, changeAt);
            auto stopped = playingClock (unityRate);
            stopped.playing = false;
            const auto left = renderLeft (track, stopped, changeAt, changeAt);
            expectEquals (loudest (left, rampSamples, static_cast<int> (left.size())), muted);
        }

        beginTest (keepsStorage);
        {
            VoiceTrack track;
            track.prepare (sampleRate, smallPrepared);
            track.setAudio (toneFile (double {}, fileSeconds));
            const auto* storage = track.inputStorage();
            bool sameStorage = true;
            for (const double rate : { slowerRate, fasterRate, VoiceTrack::fastestRate, VoiceTrack::slowestRate })
            {
                juce::AudioBuffer<float> output (stereo, largeBlock);
                for (int blockIndex {}; blockIndex < manyBlocks; ++blockIndex)
                {
                    output.clear();
                    track.render (output.getArrayOfWritePointers(), stereo, largeBlock, playingClock (rate),
                                  blockIndex * largeBlock / sampleRate);
                    sameStorage = sameStorage && track.inputStorage() == storage;
                }
            }
            expect (sameStorage);
        }

        beginTest (retiresOldAudio);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (toneFile (double {}, fileSeconds));
            renderLeft (track, playingClock (unityRate), double {}, changeAt);
            expectEquals (track.retiredCount(), noneRetired);
            track.setAudio (toneFile (phraseStart, phraseEnd));
            renderLeft (track, playingClock (unityRate), changeAt, changeAt);
            expectEquals (track.retiredCount(), oneRetired);      // still alive: the callback did not free it
            expectEquals (track.releaseRetired(), oneRetired);    // the timer (message thread) does
            expectEquals (track.retiredCount(), noneRetired);
        }

        beginTest (heardInSync);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (toneFile (phraseStart, fileSeconds));
            renderLeft (track, playingClock (unityRate), double {}, changeAt);
            auto faster = playingClock (fasterRate);
            faster.songSeconds = changeAt;
            faster.wallSeconds = changeAt;
            const auto left = renderLeft (track, faster, changeAt, shortRender);
            // The phrase at song second 2 is due at wall 1 + (2 - 1) / 1.25 s: 0.8 s after the change.
            const double due = (phraseStart - changeAt) / fasterRate;
            expectWithinAbsoluteError (firstHeard (left) / sampleRate, due, inSyncSeconds);
        }

        beginTest (rateChangeDrops);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (toneFile (double {}, fileSeconds));
            renderLeft (track, playingClock (unityRate), double {}, changeAt);
            track.prepare (otherDeviceRate, blockSize);   // the device restarts at another rate
            const auto left = renderLeft (track, playingClock (unityRate), changeAt, changeAt);
            expectEquals (loudest (left, int {}, static_cast<int> (left.size())), muted);
        }

        beginTest (restartNoClick);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (toneFile (double {}, fileSeconds));
            auto left = renderLeft (track, playingClock (unityRate), double {}, restartAfter);
            auto again = playingClock (unityRate);   // Start again: a new generation, back to song second 0
            again.generation = firstStart + firstStart;
            again.wallSeconds = left.size() / sampleRate;
            const auto after = renderLeft (track, again, again.wallSeconds, changeAt);
            left.insert (left.end(), after.begin(), after.end());
            float largestStep {};
            for (size_t index = previousSample; index < left.size(); ++index)
                largestStep = std::max (largestStep, std::abs (left[index] - left[index - previousSample]));
            expectLessThan (largestStep, smoothStep);
        }

        beginTest (decodeOnTime);
        {
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile (decodeFolder, {});
            folder.createDirectory();
            const auto file = folder.getChildFile (decodeFileName);
            {
                juce::AudioBuffer<float> click (stereo, static_cast<int> (decodeSeconds * fileRate));
                click.clear();
                for (int channel {}; channel < stereo; ++channel)
                    click.setSample (channel, clickFrame, clickLevel);
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), fileRate,
                                                                                      static_cast<unsigned int> (stereo), bitsPerSample, {}, int {}));
                expect (writer != nullptr);
                if (writer != nullptr)
                    writer->writeFromAudioSampleBuffer (click, int {}, click.getNumSamples());
            }
            juce::AudioFormatManager formats;
            formats.registerBasicFormats();
            juce::String error;
            const auto audio = VoiceAudio::decode (file, formats, sampleRate, error);
            expect (audio != nullptr, error);
            if (audio != nullptr)
            {
                int peak {};
                for (int frame {}; frame < audio->numFrames(); ++frame)
                    if (std::abs (audio->channel (leftChannel)[frame]) > std::abs (audio->channel (leftChannel)[peak]))
                        peak = frame;
                expectWithinAbsoluteError (peak, static_cast<int> (clickSecond * sampleRate), oneSample);
            }
            folder.deleteRecursively();
        }

        beginTest (noAudioSilent);
        {
            VoiceTrack track;
            track.prepare (sampleRate, blockSize);
            track.setAudio (std::make_unique<VoiceAudio>());
            const auto left = renderLeft (track, playingClock (unityRate), double {}, changeAt);
            expectEquals (loudest (left, int {}, static_cast<int> (left.size())), muted);
        }
    }
};

static VoiceTrackTest voiceTrackTest;
