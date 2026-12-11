#include <JuceHeader.h>
#include "Styles/StyleVoice.h"
#include "Common/PersistedKeys.h"

/*  A style's voice track settings and model (spec 2026-12-11-voice-track, decisions 1-3): saved with the style (an old
    style loads the defaults), the song's voice found beside its MIDI, the tempo mode Song when a voice is found and
    Fixed (as before) otherwise, each part's level = fader x MUTE. */
namespace StyleVoiceTestValues
{
    const juce::String testName     = "Style voice";
    const juce::String testCategory = "Unit";

    const juce::String oldStyleDefaults = "a style saved before the voice track loads automatic, beside the song, full, not muted";
    const juce::String roundTrips       = "tempo mode, files, volumes and mutes round-trip through the style's JSON";
    const juce::String automaticNotSaved = "an automatic tempo mode writes no key";
    const juce::String unknownMode      = "an unknown tempo mode text loads as automatic";
    const juce::String volumeClamped    = "a saved volume outside 0-127 is clamped";
    const juce::String songWithVoice    = "a song with a lead voice beside it: lead found, backing none, Song mode";
    const juce::String filesReported    = "the host is told once when the files to load change, not again for the same song";
    const juce::String settlesOnce      = "an automatic style with a voice settles into an explicit Song, once";
    const juce::String songWithoutVoice = "a song with no voice stays Fixed (as before) and does not settle";
    const juce::String explicitWins     = "an explicit Fixed wins over a found voice";
    const juce::String timelineFromSong = "the timeline is the song's tempo map in the mode in effect";
    const juce::String gainFollows      = "a part's gain is fader / 127, zero while muted; every change is reported";
    const juce::String loadStates       = "a part is loading until the engine reports it ready or unreadable";
    const juce::String openOnce         = "opening a style sets its settings and song together: one file change, to the new song's voice";
    const juce::String chosenMissing    = "a chosen file that is gone is missing; the MIDI side is untouched";

    const juce::String folderName   = "style-voice-test";
    const juce::String songName     = "song.mid";
    const juce::String bareSongName = "bare.mid";
    const juce::String bareFolder   = "bare";
    const juce::String chosenName   = "take.wav";
    const juce::String goneName     = "gone.wav";
    const juce::String someBytes    = "x";
    const juce::String nonsenseMode = "sometimes";

    constexpr double halfVolume   = 64.0;
    constexpr double tooLoud      = 300.0;
    constexpr double tooQuiet     = -5.0;
    constexpr int    ticksPerQuarter = 480;
    constexpr double microsPerMinute = 60000000.0;
    constexpr double firstTempo   = 150.0;
    constexpr double secondTempo  = 170.0;
    constexpr int    tempoChangeBeat = 8;
    constexpr int    lastBeat     = 32;
    constexpr int    noteChannel  = 1;
    constexpr int    note         = 60;
    constexpr juce::uint8 velocity = 100;
    constexpr float  silent       = 0.0f;
    constexpr float  fullGain     = 1.0f;
    constexpr float  gainTolerance = 1.0e-6f;
    constexpr double tolerance    = 1.0e-9;
    constexpr int    oneReport    = 1;
    constexpr int    noReports    = 0;
}

using namespace StyleVoiceTestValues;

namespace
{
    void writeSong (const juce::File& file)
    {
        juce::MidiFile midi;
        midi.setTicksPerQuarterNote (ticksPerQuarter);
        juce::MidiMessageSequence track;
        track.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (microsPerMinute / firstTempo)).withTimeStamp (double {}));
        track.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (microsPerMinute / secondTempo))
                            .withTimeStamp (static_cast<double> (tempoChangeBeat * ticksPerQuarter)));
        track.addEvent (juce::MidiMessage::noteOn (noteChannel, note, velocity).withTimeStamp (double {}));
        track.addEvent (juce::MidiMessage::noteOff (noteChannel, note).withTimeStamp (static_cast<double> (lastBeat * ticksPerQuarter)));
        midi.addTrack (track);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        midi.writeTo (stream);
    }

    StyleVoiceSettings roundTrip (const StyleVoiceSettings& settings)
    {
        juce::DynamicObject::Ptr object (new juce::DynamicObject());
        settings.writeTo (*object);
        const auto parsed = juce::JSON::parse (juce::JSON::toString (juce::var (object.get())));
        return StyleVoiceSettings::readFrom (*parsed.getDynamicObject());
    }
}

class StyleVoiceTest : public juce::UnitTest
{
public:
    StyleVoiceTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        checkSettings();

        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile (folderName, {});
        folder.createDirectory();
        const auto song = folder.getChildFile (songName);
        writeSong (song);
        folder.getChildFile (VoiceParts::fileName (VoicePart::lead)).replaceWithText (someBytes);
        const auto bare = folder.getChildFile (bareFolder).getChildFile (bareSongName);
        bare.getParentDirectory().createDirectory();
        writeSong (bare);

        checkSongWithVoice (song);
        checkSongWithoutVoice (bare);
        checkGains();
        checkLoadStates (song, folder);
        checkOpenOnce (song, bare, folder);

        folder.deleteRecursively();
    }

private:
    void checkSettings()
    {
        beginTest (oldStyleDefaults);
        {
            juce::DynamicObject oldStyle;
            oldStyle.setProperty (AllStylesJsonKeys::name, someBytes);
            const auto settings = StyleVoiceSettings::readFrom (oldStyle);
            expect (settings.tempoMode == StyleTempoMode::automatic);
            for (const auto part : VoiceParts::all)
            {
                expect (settings.part (part).file.isEmpty());
                expectEquals (settings.part (part).volume, VoicePartSettings::fullVolume);
                expect (! settings.part (part).muted);
            }
        }

        beginTest (roundTrips);
        {
            StyleVoiceSettings settings;
            settings.tempoMode = StyleTempoMode::song;
            settings.part (VoicePart::lead).file = someBytes;
            settings.part (VoicePart::lead).volume = halfVolume;
            settings.part (VoicePart::backing).muted = true;
            const auto loaded = roundTrip (settings);
            expect (loaded.tempoMode == StyleTempoMode::song);
            expectEquals (loaded.part (VoicePart::lead).file, someBytes);
            expectEquals (loaded.part (VoicePart::lead).volume, halfVolume);
            expect (! loaded.part (VoicePart::lead).muted);
            expect (loaded.part (VoicePart::backing).muted);
            expectEquals (loaded.part (VoicePart::backing).volume, VoicePartSettings::fullVolume);

            settings.tempoMode = StyleTempoMode::fixed;
            expect (roundTrip (settings).tempoMode == StyleTempoMode::fixed);
        }

        beginTest (automaticNotSaved);
        {
            juce::DynamicObject object;
            StyleVoiceSettings {}.writeTo (object);
            expect (! object.hasProperty (AllStylesJsonKeys::tempoMode));
        }

        beginTest (unknownMode);
        {
            juce::DynamicObject object;
            object.setProperty (AllStylesJsonKeys::tempoMode, nonsenseMode);
            expect (StyleVoiceSettings::readFrom (object).tempoMode == StyleTempoMode::automatic);
        }

        beginTest (volumeClamped);
        {
            juce::DynamicObject object;
            object.setProperty (AllStylesJsonKeys::voiceLeadVolume, tooLoud);
            object.setProperty (AllStylesJsonKeys::voiceBackingVolume, tooQuiet);
            const auto settings = StyleVoiceSettings::readFrom (object);
            expectEquals (settings.part (VoicePart::lead).volume, VoicePartSettings::fullVolume);
            expectEquals (settings.part (VoicePart::backing).volume, VoicePartSettings::silentVolume);
        }
    }

    void checkSongWithVoice (const juce::File& song)
    {
        beginTest (songWithVoice);
        StyleVoice voice;
        int reports {};
        voice.onFilesChanged = [&reports] { ++reports; };
        voice.setSettings ({});
        expect (voice.setSong (song));
        expect (voice.location (VoicePart::lead).source == VoiceLocation::Source::found);
        expect (voice.location (VoicePart::backing).source == VoiceLocation::Source::none);
        expect (voice.fileToLoad (VoicePart::backing) == juce::File());
        expect (voice.hasVoice());
        expect (voice.tempoMode() == TempoMode::song);

        beginTest (filesReported);
        expectEquals (reports, oneReport);
        expect (! voice.setSong (song));
        expectEquals (reports, oneReport);

        beginTest (settlesOnce);
        expect (voice.settleAutomaticMode());
        expect (voice.getSettings().tempoMode == StyleTempoMode::song);
        expect (! voice.settleAutomaticMode());

        beginTest (timelineFromSong);
        {
            const auto timeline = voice.timeline();
            expect (timeline.mode() == TempoMode::song);
            expect (timeline.tempoMap().hasTempoChanges());
            expectWithinAbsoluteError (timeline.referenceTempo(), SongTimeline::referenceTempoOf (timeline.tempoMap()), tolerance);
        }

        beginTest (explicitWins);
        {
            StyleVoiceSettings fixedSettings;
            fixedSettings.tempoMode = StyleTempoMode::fixed;
            StyleVoice fixedVoice;
            fixedVoice.setSettings (fixedSettings);
            fixedVoice.setSong (song);
            expect (fixedVoice.hasVoice());
            expect (fixedVoice.tempoMode() == TempoMode::fixed);
            expect (! fixedVoice.settleAutomaticMode());
        }
    }

    void checkSongWithoutVoice (const juce::File& bare)
    {
        beginTest (songWithoutVoice);
        StyleVoice voice;
        int reports {};
        voice.onFilesChanged = [&reports] { ++reports; };
        voice.setSettings ({});
        voice.setSong (bare);
        expect (! voice.hasVoice());
        expect (voice.tempoMode() == TempoMode::fixed);
        expect (! voice.settleAutomaticMode());
        expect (voice.getSettings().tempoMode == StyleTempoMode::automatic);
        expectEquals (reports, noReports);
    }

    void checkGains()
    {
        beginTest (gainFollows);
        StyleVoice voice;
        std::vector<std::pair<VoicePart, float>> reported;
        voice.onGainChanged = [&reported] (VoicePart part, float gain) { reported.push_back ({ part, gain }); };
        voice.setSettings ({});
        expectEquals (static_cast<int> (reported.size()), VoiceParts::count);   // a style's levels go to the engine when it opens
        reported.clear();

        voice.setVolume (VoicePart::lead, halfVolume);
        const auto halfGain = static_cast<float> (halfVolume / VoicePartSettings::fullVolume);
        expectWithinAbsoluteError (voice.gain (VoicePart::lead), halfGain, gainTolerance);
        expect (voice.toggleMuted (VoicePart::lead));
        expectWithinAbsoluteError (voice.gain (VoicePart::lead), silent, gainTolerance);
        expect (! voice.toggleMuted (VoicePart::lead));
        expectWithinAbsoluteError (voice.gain (VoicePart::lead), halfGain, gainTolerance);

        expectEquals (static_cast<int> (reported.size()), VoiceParts::count + oneReport);
        if (! reported.empty())
        {
            expect (reported.back().first == VoicePart::lead);
            expectWithinAbsoluteError (reported.back().second, halfGain, gainTolerance);
        }
        expectWithinAbsoluteError (voice.gain (VoicePart::backing), fullGain, gainTolerance);
    }

    void checkOpenOnce (const juce::File& song, const juce::File& bare, const juce::File& folder)
    {
        beginTest (openOnce);
        StyleVoice voice;
        StyleVoiceSettings previous;   // the style open before: a chosen lead file, and another song
        previous.part (VoicePart::lead).file = folder.getChildFile (chosenName).getFullPathName();
        folder.getChildFile (chosenName).replaceWithText (someBytes);
        voice.setSettings (previous);
        voice.setSong (bare);

        int reports {};
        voice.onFilesChanged = [&reports] { ++reports; };
        voice.open ({}, song);
        expectEquals (reports, oneReport);   // not first to the old song's file, then to the new one
        expectEquals (voice.fileToLoad (VoicePart::lead).getFullPathName(),
                      song.getSiblingFile (VoiceParts::fileName (VoicePart::lead)).getFullPathName());
        expect (voice.tempoMode() == TempoMode::song);
    }

    void checkLoadStates (const juce::File& song, const juce::File& folder)    {
        beginTest (loadStates);
        StyleVoice voice;
        voice.setSettings ({});
        voice.setSong (song);
        const auto leadFile = voice.fileToLoad (VoicePart::lead);
        expect (voice.state (VoicePart::lead) == StyleVoice::PartState::loading);
        expect (voice.state (VoicePart::backing) == StyleVoice::PartState::none);
        voice.loadFinished (VoicePart::lead, folder.getChildFile (chosenName), true);   // an older request: ignored
        expect (voice.state (VoicePart::lead) == StyleVoice::PartState::loading);
        voice.loadFinished (VoicePart::lead, leadFile, false);
        expect (voice.state (VoicePart::lead) == StyleVoice::PartState::unreadable);
        voice.loadFinished (VoicePart::lead, leadFile, true);
        expect (voice.state (VoicePart::lead) == StyleVoice::PartState::ready);

        beginTest (chosenMissing);
        voice.chooseFile (VoicePart::backing, folder.getChildFile (goneName).getFullPathName());
        expect (voice.state (VoicePart::backing) == StyleVoice::PartState::missing);
        expect (voice.fileToLoad (VoicePart::backing) == juce::File());
        expect (voice.state (VoicePart::lead) == StyleVoice::PartState::ready);
    }
};

static StyleVoiceTest styleVoiceTest;
