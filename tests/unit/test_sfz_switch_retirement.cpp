#include <JuceHeader.h>
#include "Audio/AudioHandler.h"
#include "Audio/SoundRetirement.h"
#include "MidiHandler.h"
#include <thread>

/*  Switching a channel's SFZ replaces its sfzero::Sound, which owns every sample of the instrument (hundreds of MB for a
    piano). It used to be freed wherever its last reference dropped: by the audio thread when the last voice still
    playing it ended (measured 7.5 ms in Release, 16.5 ms in Debug, against a 10.7 ms block), or inside the synth lock
    the audio callback waits on. A replaced sound is now retired and freed by the message thread once nothing plays it
    (spec: docs/superpowers/specs/2026-12-01-sfz-switch-free-off-audio-thread-design.md). */

namespace SoundRetirementTestValues
{
    const juce::String testName     = "SFZ switch retirement";
    const juce::String testCategory = "Unit";

    const juce::String keptWhileStillPlayed   = "a retired sound something still plays is not freed by the release";
    const juce::String holderDoesNotFreeIt    = "the last player letting go (on another thread) does not free it there";
    const juce::String releaseFreesItHere     = "the next release frees it, on the releasing thread";
    const juce::String unheldFreedAtOnce      = "a retired sound nothing plays is freed by the next release";
    const juce::String switchKeepsOldSound    = "switching a channel's SFZ with a note held keeps the old sound alive off the audio thread";

    const juce::String fakeDeviceName    = "Fake output";
    const juce::String fakeDeviceType    = "Fake";
    const juce::String fixtureFolderName = "sfz-switch-retirement-test";
    const juce::String toneFileName      = "tone.wav";
    const juce::String firstSfzFileName  = "first.sfz";
    const juce::String secondSfzFileName = "second.sfz";
    const juce::String sfzContents       = "<region> sample=tone.wav lokey=0 hikey=127";

    constexpr int    noSounds          = 0;
    constexpr int    oneSound          = 1;
    constexpr double sampleRate        = 48000.0;
    constexpr int    blockSize         = 512;
    constexpr int    bitDepth          = 32;
    constexpr int    noLatency         = 0;
    constexpr int    stereo            = 2;
    constexpr int    firstSample       = 0;
    constexpr int    midiChannel       = 1;
    constexpr int    heldNote          = 60;
    constexpr juce::uint8 velocity     = 100;
    constexpr int    toneChannelCount  = 1;
    constexpr int    toneBitDepth      = 16;
    constexpr double toneSeconds       = 4.0;    // far longer than the test runs: only the note-off ends the voice
    constexpr double toneFrequency     = 440.0;
    constexpr float  toneLevel         = 0.5f;
    constexpr int    waitAttempts      = 300;
    constexpr int    attemptPauseMs    = 10;
    constexpr int    releaseBlocks     = 200;    // ~2 s of audio: the voice's release has ended long before
    constexpr float  audibleLevel      = 0.001f; // -60 dBFS

    // Switches on one channel queued faster than they load: they used to swap concurrently.
    const juce::String rapidSwitchesLeaveNothing = "rapid switches on one channel retire each replaced sound once and leave none behind";
    const juce::String rapidFixtureFolderName    = "sfz-rapid-switch-test";
    constexpr int    rapidSwitches      = 24;
    constexpr int    filesToAlternate   = 2;
    constexpr int    rapidWaitAttempts  = 1000;
}

using namespace SoundRetirementTestValues;

namespace
{
    /** A sound that records when, and on which thread, it is destroyed. */
    struct ProbeSound : public juce::SynthesiserSound
    {
        ProbeSound (bool& destroyedFlag, std::thread::id& destroyedOnThread) : destroyed (destroyedFlag), destroyedOn (destroyedOnThread) {}
        ~ProbeSound() override { destroyed = true; destroyedOn = std::this_thread::get_id(); }
        bool appliesToNote (int) override    { return true; }
        bool appliesToChannel (int) override { return true; }

        bool& destroyed;
        std::thread::id& destroyedOn;
    };

    class RetirementTestDevice : public juce::AudioIODevice
    {
    public:
        RetirementTestDevice() : juce::AudioIODevice (fakeDeviceName, fakeDeviceType) {}

        juce::StringArray getOutputChannelNames() override { return {}; }
        juce::StringArray getInputChannelNames() override { return {}; }
        juce::Array<double> getAvailableSampleRates() override { return { sampleRate }; }
        juce::Array<int> getAvailableBufferSizes() override { return { blockSize }; }
        int getDefaultBufferSize() override { return blockSize; }
        juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
        void close() override {}
        bool isOpen() override { return true; }
        void start (juce::AudioIODeviceCallback*) override {}
        void stop() override {}
        bool isPlaying() override { return true; }
        juce::String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return blockSize; }
        double getCurrentSampleRate() override { return sampleRate; }
        int getCurrentBitDepth() override { return bitDepth; }
        juce::BigInteger getActiveOutputChannels() const override { return {}; }
        juce::BigInteger getActiveInputChannels() const override { return {}; }
        int getOutputLatencyInSamples() override { return noLatency; }
        int getInputLatencyInSamples() override { return noLatency; }
    };
}

class SfzSwitchRetirementTest : public juce::UnitTest
{
public:
    SfzSwitchRetirementTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        {
            bool destroyed = false;
            std::thread::id destroyedOn;
            SoundRetirement retirement;
            juce::SynthesiserSound::Ptr voiceReference (new ProbeSound (destroyed, destroyedOn));
            retirement.retire (voiceReference);

            beginTest (keptWhileStillPlayed);
            expectEquals (retirement.releaseUnused(), noSounds);
            expect (! destroyed);
            expectEquals (retirement.size(), oneSound);

            beginTest (holderDoesNotFreeIt);
            std::thread audioSide ([&voiceReference] { voiceReference = nullptr; });
            audioSide.join();
            expect (! destroyed);

            beginTest (releaseFreesItHere);
            expectEquals (retirement.releaseUnused(), oneSound);
            expect (destroyed);
            expect (destroyedOn == std::this_thread::get_id());
            expectEquals (retirement.size(), noSounds);
        }

        beginTest (unheldFreedAtOnce);
        {
            bool destroyed = false;
            std::thread::id destroyedOn;
            SoundRetirement retirement;
            retirement.retire (new ProbeSound (destroyed, destroyedOn));
            expect (! destroyed);
            expectEquals (retirement.releaseUnused(), oneSound);
            expect (destroyed);
        }

        beginTest (switchKeepsOldSound);
        {
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (fixtureFolderName);
            folder.deleteRecursively();
            folder.createDirectory();
            writeTone (folder.getChildFile (toneFileName));
            folder.getChildFile (firstSfzFileName).replaceWithText (sfzContents);
            folder.getChildFile (secondSfzFileName).replaceWithText (sfzContents);

            {
                MidiDevice device;
                MidiHandler handler (device);
                AudioHandler synth (handler);
                RetirementTestDevice output;
                synth.audioDeviceAboutToStart (&output);

                synth.loadSfz (folder.getChildFile (firstSfzFileName), midiChannel);
                bool sounding = false;
                for (int attempt {}; attempt < waitAttempts && ! sounding; ++attempt)
                {
                    handler.injectMidiMessage (juce::MidiMessage::noteOn (midiChannel, heldNote, velocity));
                    sounding = renderBlockLevel (synth) > audibleLevel;
                    if (! sounding)
                        juce::Thread::sleep (attemptPauseMs);
                }
                expect (sounding);

                synth.loadSfz (folder.getChildFile (secondSfzFileName), midiChannel);   // the switch, key still held
                for (int attempt {}; attempt < waitAttempts && synth.retiredSoundCount() == noSounds; ++attempt)
                    juce::Thread::sleep (attemptPauseMs);
                expectEquals (synth.retiredSoundCount(), oneSound);

                synth.releaseRetiredSounds();                      // the held note's voice still plays it
                expectEquals (synth.retiredSoundCount(), oneSound);

                handler.injectMidiMessage (juce::MidiMessage::noteOff (midiChannel, heldNote, velocity));
                for (int blockIndex {}; blockIndex < releaseBlocks; ++blockIndex)
                    renderBlockLevel (synth);                      // the voice ends here, on the "audio" side
                expectEquals (synth.retiredSoundCount(), oneSound); // ... which no longer frees the samples

                synth.releaseRetiredSounds();                      // the message thread's timer does
                expectEquals (synth.retiredSoundCount(), noSounds);
            }

            folder.deleteRecursively();
        }

        beginTest (rapidSwitchesLeaveNothing);
        {
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (rapidFixtureFolderName);
            folder.deleteRecursively();
            folder.createDirectory();
            writeTone (folder.getChildFile (toneFileName));
            folder.getChildFile (firstSfzFileName).replaceWithText (sfzContents);
            folder.getChildFile (secondSfzFileName).replaceWithText (sfzContents);

            {
                MidiDevice device;
                MidiHandler handler (device);
                AudioHandler synth (handler);

                // Each call is a real load (the file alternates), queued faster than the loads finish: the pool runs
                // several at once on the same channel.
                for (int switchIndex {}; switchIndex < rapidSwitches; ++switchIndex)
                    synth.loadSfz (folder.getChildFile (switchIndex % filesToAlternate == int {} ? firstSfzFileName : secondSfzFileName), midiChannel);

                for (int attempt {}; attempt < rapidWaitAttempts && synth.retiredSoundCount() != rapidSwitches - oneSound; ++attempt)
                    juce::Thread::sleep (attemptPauseMs);   // every load has swapped once: all sounds but the last retired
                expectEquals (synth.retiredSoundCount(), rapidSwitches - oneSound);

                synth.releaseRetiredSounds();               // nothing plays: every one of them goes
                expectEquals (synth.retiredSoundCount(), noSounds);
            }

            folder.deleteRecursively();
        }
    }

private:
    static void writeTone (const juce::File& file)
    {
        const int length = juce::roundToInt (toneSeconds * sampleRate);
        juce::AudioBuffer<float> tone (toneChannelCount, length);
        for (int sampleIndex {}; sampleIndex < length; ++sampleIndex)
            tone.setSample (firstSample, sampleIndex,
                            toneLevel * (float) std::sin (juce::MathConstants<double>::twoPi * toneFrequency * sampleIndex / sampleRate));

        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), sampleRate, toneChannelCount, toneBitDepth, {}, {}));
        if (writer != nullptr)
        {
            stream.release();   // the writer owns the stream now
            writer->writeFromAudioSampleBuffer (tone, firstSample, length);
        }
    }

    static float renderBlockLevel (AudioHandler& synth)
    {
        juce::AudioBuffer<float> block (stereo, blockSize);
        block.clear();
        synth.audioDeviceIOCallbackWithContext (nullptr, int {}, block.getArrayOfWritePointers(), stereo, blockSize, {});
        return block.getMagnitude (firstSample, blockSize);
    }
};

static SfzSwitchRetirementTest sfzSwitchRetirementTest;
