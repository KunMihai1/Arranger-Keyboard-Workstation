#include <JuceHeader.h>
#include "CurrentStyleComponent.h"

/*  Song timing in classic playback (spec 2026-12-11-voice-track, 4.2 and acceptance 5), through the real style panel:
    a song with no voice beside it plays exactly as before (Fixed); a song with its voice beside it plays in Song mode,
    at its reference tempo, every event moved to the recording's own time. The library's entry keeps the grid
    sequence (the notes page shows and edits it); only the copies handed to the player move. */
namespace SongTimingPlaybackTestValues
{
    const juce::String testName     = "Song timing in classic playback";
    const juce::String testCategory = "Unit";

    const juce::String fixedAsBefore    = "a song without a voice plays Fixed: the player gets exactly today's sequences";
    const juce::String songWithVoice    = "a song with its voice beside it settles into Song mode at its reference tempo";
    const juce::String songMovesEvents  = "Song: each note plays at the recording's time of its beat";
    const juce::String entryKeepsGrid   = "Song: the library's entry keeps the grid sequence";
    const juce::String clockStopsWithStyle = "removing the open style while it plays stops the song clock (the voice with it)";
    const juce::String emptySongKeepsTempo = "Song: emptying the style's strips leaves the tempo alone (no 120 BPM default)";
    const juce::String songChangeWaitsForStart = "Song: another song while playing keeps the speed; the next Start takes its reference tempo";
    const juce::String otherFolder  = "other-voice";

    const juce::String styleName    = "Style 1";
    const juce::String folderName   = "song-timing-test";
    const juce::String voiceFolder  = "with-voice";
    const juce::String bareFolder   = "no-voice";
    const juce::String songName     = "song.mid";
    const juce::String someBytes    = "x";

    constexpr int    ticksPerQuarter  = 480;
    constexpr double microsPerMinute  = 60000000.0;
    constexpr double secondsPerMinute = 60.0;
    constexpr double firstTempo       = 120.0;
    constexpr double secondTempo      = 60.0;
    constexpr double otherSecondTempo = 90.0;
    constexpr int    secondSlot       = 1;
    constexpr int    tempoChangeBeat  = 4;
    constexpr int    noteCount        = 8;    // one per beat, beats 0..7
    constexpr double noteLengthBeats  = 0.5;
    constexpr int    noteChannel      = 1;
    constexpr int    firstNote        = 60;
    constexpr juce::uint8 velocity    = 100;
    constexpr double styleTempo       = 100.0;
    constexpr int    firstSlot        = 0;
    constexpr int    oneTrack         = 1;
    constexpr double tolerance        = 1.0e-6;
}

using namespace SongTimingPlaybackTestValues;

namespace
{
    juce::MidiMessageSequence songNotesInTicks()
    {
        juce::MidiMessageSequence notes;
        for (int noteIndex {}; noteIndex < noteCount; ++noteIndex)
        {
            notes.addEvent (juce::MidiMessage::noteOn (noteChannel, firstNote + noteIndex, velocity).withTimeStamp (static_cast<double> (noteIndex * ticksPerQuarter)));
            notes.addEvent (juce::MidiMessage::noteOff (noteChannel, firstNote + noteIndex).withTimeStamp ((noteIndex + noteLengthBeats) * ticksPerQuarter));
        }
        notes.updateMatchedPairs();
        return notes;
    }

    void writeSong (const juce::File& file, double laterTempo = secondTempo)
    {
        juce::MidiFile midi;
        midi.setTicksPerQuarterNote (ticksPerQuarter);
        juce::MidiMessageSequence tempos;
        tempos.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (microsPerMinute / firstTempo)).withTimeStamp (double {}));
        tempos.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (microsPerMinute / laterTempo))
                             .withTimeStamp (static_cast<double> (tempoChangeBeat * ticksPerQuarter)));
        midi.addTrack (tempos);
        midi.addTrack (songNotesInTicks());
        file.getParentDirectory().createDirectory();
        file.deleteFile();
        juce::FileOutputStream stream (file);
        midi.writeTo (stream);
    }

    /** The library entry as IOHelper builds it: the track's events in seconds at the file's first tempo. */
    TrackEntry entryFor (const juce::File& song)
    {
        TrackEntry entry;
        entry.uuid = TrackEntry::generateUUID();
        entry.file = song;
        entry.type = TrackType::Melodic;
        entry.originalBPM = firstTempo;
        auto events = songNotesInTicks();
        for (int eventIndex {}; eventIndex < events.getNumEvents(); ++eventIndex)
        {
            auto& message = events.getEventPointer (eventIndex)->message;
            message.setTimeStamp (message.getTimeStamp() / ticksPerQuarter * secondsPerMinute / firstTempo);
        }
        entry.originalSequenceTicks = events;
        entry.sequence = events;
        return entry;
    }

    std::vector<double> noteOnTimes (const juce::MidiMessageSequence& sequence)
    {
        std::vector<double> times;
        for (int eventIndex {}; eventIndex < sequence.getNumEvents(); ++eventIndex)
            if (sequence.getEventPointer (eventIndex)->message.isNoteOn())
                times.push_back (sequence.getEventTime (eventIndex));
        return times;
    }
}

class SongTimingPlaybackTest : public juce::UnitTest
{
public:
    SongTimingPlaybackTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile (folderName, {});
        const auto bareSong = folder.getChildFile (bareFolder).getChildFile (songName);
        const auto voicedSong = folder.getChildFile (voiceFolder).getChildFile (songName);
        writeSong (bareSong);
        writeSong (voicedSong);
        voicedSong.getSiblingFile (VoiceParts::fileName (VoicePart::lead)).replaceWithText (someBytes);
        const auto otherSong = folder.getChildFile (otherFolder).getChildFile (songName);
        writeSong (otherSong, otherSecondTempo);
        otherSong.getSiblingFile (VoiceParts::fileName (VoicePart::lead)).replaceWithText (someBytes);

        beginTest (fixedAsBefore);
        {
            auto entry = entryFor (bareSong);
            std::unordered_map<juce::Uuid, TrackEntry*> entries { { entry.uuid, &entry } };
            CurrentStyleComponent panel (styleName, entries, {}, {});
            panel.setMidiInjectCallback ([] (const juce::MidiMessage&) {});
            panel.getAllTracks()[firstSlot]->setUUID (entry.uuid);
            panel.setTempo (styleTempo);
            expect (panel.startPlaying());
            expect (panel.getTempoMode() == TempoMode::fixed);
            expectEquals (panel.getTempo(), styleTempo);
            expectEquals (static_cast<int> (panel.getTrackPlayer()->getCurrentTracks().size()), oneTrack);
            if (panel.getTrackPlayer()->getCurrentTracks().empty())
                return;
            const auto& played = panel.getTrackPlayer()->getCurrentTracks().front().sequence;
            expectEquals (played.getNumEvents(), entry.sequence.getNumEvents());
            bool identical = played.getNumEvents() == entry.sequence.getNumEvents();
            for (int eventIndex {}; identical && eventIndex < played.getNumEvents(); ++eventIndex)
                identical = played.getEventTime (eventIndex) == entry.sequence.getEventTime (eventIndex)
                         && played.getEventPointer (eventIndex)->message.getRawDataSize() == entry.sequence.getEventPointer (eventIndex)->message.getRawDataSize();
            expect (identical);
            panel.stopPlaying (false);
        }

        beginTest (songWithVoice);
        {
            auto entry = entryFor (voicedSong);
            std::unordered_map<juce::Uuid, TrackEntry*> entries { { entry.uuid, &entry } };
            CurrentStyleComponent panel (styleName, entries, {}, {});
            panel.setMidiInjectCallback ([] (const juce::MidiMessage&) {});
            panel.getAllTracks()[firstSlot]->setUUID (entry.uuid);
            panel.setTempo (styleTempo);
            expect (panel.startPlaying());
            expect (panel.getTempoMode() == TempoMode::song);

            juce::FileInputStream stream (voicedSong);
            juce::MidiFile midi;
            midi.readFrom (stream);
            const SongTimeline timeline (TempoMode::song, SongTempoMap::fromMidiFile (midi));
            expectWithinAbsoluteError (panel.getTempo(), timeline.referenceTempo(), tolerance);

            beginTest (songMovesEvents);
            expectEquals (static_cast<int> (panel.getTrackPlayer()->getCurrentTracks().size()), oneTrack);
            if (panel.getTrackPlayer()->getCurrentTracks().empty())
                return;
            const auto played = noteOnTimes (panel.getTrackPlayer()->getCurrentTracks().front().sequence);
            expectEquals (static_cast<int> (played.size()), noteCount);
            for (int beat {}; beat < static_cast<int> (played.size()); ++beat)
                expectWithinAbsoluteError (played[static_cast<size_t> (beat)],
                                           timeline.tempoMap().secondsAt (beat) * timeline.referenceTempo() / panel.getTempo(), tolerance);

            beginTest (entryKeepsGrid);
            const auto grid = noteOnTimes (entry.sequence);
            for (int beat {}; beat < static_cast<int> (grid.size()); ++beat)
                expectWithinAbsoluteError (grid[static_cast<size_t> (beat)], beat * secondsPerMinute / panel.getTempo(), tolerance);
            panel.stopPlaying (false);
        }

        beginTest (clockStopsWithStyle);
        {
            auto entry = entryFor (voicedSong);
            std::unordered_map<juce::Uuid, TrackEntry*> entries { { entry.uuid, &entry } };
            auto share = std::make_shared<SongClockShare>();
            {
                CurrentStyleComponent panel (styleName, entries, {}, {});
                panel.setMidiInjectCallback ([] (const juce::MidiMessage&) {});
                panel.setSongClock (share);
                panel.getAllTracks()[firstSlot]->setUUID (entry.uuid);
                expect (panel.startPlaying());
                expect (share->read().playing);
            }   // Display::onStyleRemove resets the open style while it plays
            expect (! share->read().playing);
        }

        beginTest (emptySongKeepsTempo);
        {
            auto entry = entryFor (voicedSong);
            std::unordered_map<juce::Uuid, TrackEntry*> entries { { entry.uuid, &entry } };
            CurrentStyleComponent panel (styleName, entries, {}, {});
            panel.setMidiInjectCallback ([] (const juce::MidiMessage&) {});
            panel.getAllTracks()[firstSlot]->setUUID (entry.uuid);
            expect (panel.startPlaying());
            panel.stopPlaying (false);
            const double reference = panel.getTempo();
            panel.removingTrack (entry.uuid);   // the style's only strip is emptied
            expectWithinAbsoluteError (panel.getTempo(), reference, tolerance);
        }

        beginTest (songChangeWaitsForStart);
        {
            auto entry = entryFor (voicedSong);
            auto other = entryFor (otherSong);
            std::unordered_map<juce::Uuid, TrackEntry*> entries { { entry.uuid, &entry }, { other.uuid, &other } };
            CurrentStyleComponent panel (styleName, entries, {}, {});
            panel.setMidiInjectCallback ([] (const juce::MidiMessage&) {});
            panel.getAllTracks()[firstSlot]->setUUID (entry.uuid);
            panel.getAllTracks()[secondSlot]->setUUID (other.uuid);
            expect (panel.startPlaying());
            const double firstReference = panel.getTempo();
            panel.removingTrack (entry.uuid);   // while playing: the second strip's song is the style's song now
            expectWithinAbsoluteError (panel.getTempo(), firstReference, tolerance);
            expectWithinAbsoluteError (panel.getTrackPlayer()->getTempo(), firstReference, tolerance);
            panel.stopPlaying (false);

            expect (panel.startPlaying());
            juce::FileInputStream stream (otherSong);
            juce::MidiFile midi;
            midi.readFrom (stream);
            const auto otherReference = SongTimeline::referenceTempoOf (SongTempoMap::fromMidiFile (midi));
            expect (std::abs (otherReference - firstReference) > tolerance);
            expectWithinAbsoluteError (panel.getTempo(), otherReference, tolerance);
            panel.stopPlaying (false);
        }

        folder.deleteRecursively();
    }
};

static SongTimingPlaybackTest songTimingPlaybackTest;
