#include <JuceHeader.h>
#include "Audio/VoiceFileLocator.h"

/*  Finding a song's voice (spec 2026-12-11-voice-track, 3.4 and decision 3): yt2midi writes vocals_lead.wav and
    vocals_backing.wav next to song.mid; a file chosen for the style wins, and one that is gone is reported missing. */
namespace VoiceFileLocatorTestValues
{
    const juce::String testName     = "Voice file locator";
    const juce::String testCategory = "Unit";

    const juce::String besideTheSong  = "each part's yt2midi file beside the song's MIDI is found";
    const juce::String chosenWins     = "a chosen file wins over the one beside the song";
    const juce::String chosenMissing  = "a chosen file that is gone is missing (and keeps its name)";
    const juce::String nothingThere   = "no file beside the song: none";
    const juce::String noSong         = "no song and nothing chosen: none";
    const juce::String relativePath   = "a stored path that is not absolute is missing, not an assert";

    const juce::String folderName     = "voice-locator-test";
    const juce::String songFileName   = "song.mid";
    const juce::String otherFileName  = "my-take.wav";
    const juce::String goneFileName   = "gone.wav";
    const juce::String emptyFolder    = "empty";
    const juce::String relativeStored = "vocals.wav";
    const juce::String someBytes      = "x";
}

using namespace VoiceFileLocatorTestValues;

class VoiceFileLocatorTest : public juce::UnitTest
{
public:
    VoiceFileLocatorTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile (folderName, {});
        folder.createDirectory();
        const auto song = folder.getChildFile (songFileName);
        song.replaceWithText (someBytes);
        for (const auto part : VoiceParts::all)
            folder.getChildFile (VoiceParts::fileName (part)).replaceWithText (someBytes);
        const auto other = folder.getChildFile (otherFileName);
        other.replaceWithText (someBytes);

        beginTest (besideTheSong);
        for (const auto part : VoiceParts::all)
        {
            const auto location = VoiceFileLocator::locate (part, {}, song);
            expect (location.source == VoiceLocation::Source::found);
            expect (location.hasFile());
            expectEquals (location.file.getFullPathName(), folder.getChildFile (VoiceParts::fileName (part)).getFullPathName());
        }

        beginTest (chosenWins);
        {
            const auto location = VoiceFileLocator::locate (VoicePart::lead, other.getFullPathName(), song);
            expect (location.source == VoiceLocation::Source::chosen);
            expectEquals (location.file.getFullPathName(), other.getFullPathName());
        }

        beginTest (chosenMissing);
        {
            const auto gone = folder.getChildFile (goneFileName);
            const auto location = VoiceFileLocator::locate (VoicePart::backing, gone.getFullPathName(), song);
            expect (location.source == VoiceLocation::Source::missing);
            expect (! location.hasFile());
            expectEquals (location.file.getFileName(), goneFileName);
        }

        beginTest (nothingThere);
        {
            const auto empty = folder.getChildFile (emptyFolder);
            empty.createDirectory();
            const auto location = VoiceFileLocator::locate (VoicePart::lead, {}, empty.getChildFile (songFileName));
            expect (location.source == VoiceLocation::Source::none);
            expect (! location.hasFile());
        }

        beginTest (noSong);
        expect (VoiceFileLocator::locate (VoicePart::lead, {}, {}).source == VoiceLocation::Source::none);

        beginTest (relativePath);
        expect (VoiceFileLocator::locate (VoicePart::lead, relativeStored, song).source == VoiceLocation::Source::missing);

        folder.deleteRecursively();
    }
};

static VoiceFileLocatorTest voiceFileLocatorTest;
