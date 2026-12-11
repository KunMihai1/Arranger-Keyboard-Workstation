#include <JuceHeader.h>
#include "Playback/SongTimeline.h"
#include "Playback/SongClockShare.h"
#include "Playback/TempoClock.h"

/*  Song timing (spec 2026-12-11-voice-track, sections 2 and 4.2): Fixed plays the MIDI on a straight grid and warps the
    voice to it; Song plays the recording's own timing at one rate. The player publishes where it is on the song for the
    audio thread through SongClockShare. */
namespace SongTimelineTestValues
{
    const juce::String testName     = "Song timeline";
    const juce::String testCategory = "Unit";

    const juce::String referenceRounds = "the reference tempo is the song's average on the knob's 1 BPM step";
    const juce::String songMoves       = "Song: a grid time moves to M.secondsAt(beat) x reference / start tempo";
    const juce::String oneTempoSame    = "Song on a one-tempo file: every time stays where it is";
    const juce::String fixedUnchanged  = "Fixed: grid times stay where they are";
    const juce::String keepsPairs      = "moving a sequence keeps its order and its note-off pairs";
    const juce::String songReading     = "Song: song seconds = clock beats x 60 / reference, rate = live / reference";
    const juce::String fixedReading    = "Fixed: the beat is the grid's, the rate follows the bar's tempo";
    const juce::String fixedFollows    = "Fixed, played: the published song time reaches M.secondsAt on every bar line and the rate integrates to it";
    const juce::String shareAfterStart = "the share after Start: playing, a new generation, song second 0";
    const juce::String shareKeepsPlace = "a tempo change mid-play keeps the song position and changes the rate";
    const juce::String shareAfterStop  = "the share after Stop: not playing, the last position kept";

    constexpr int    ticksPerQuarter  = 480;
    constexpr double microsPerMinute  = 60000000.0;
    constexpr double secondsPerMinute = 60.0;
    constexpr double tempo120         = 120.0;
    constexpr double tempo60          = 60.0;
    constexpr double tempo150         = 150.0;
    constexpr double tempo180         = 180.0;
    constexpr double averageInput     = 159.7;
    constexpr double startTempo       = 100.0;
    constexpr double liveTempo        = 130.0;
    constexpr int    tempoChangeBeat  = 4;
    constexpr int    lastNoteBeat     = 12;
    constexpr int    noteChannel      = 1;
    constexpr int    note             = 60;
    constexpr juce::uint8 velocity    = 100;
    constexpr double tolerance        = 1.0e-9;
    constexpr double looseTolerance   = 1.0e-6;
    constexpr double gridTimes[]      = { 0.0, 0.3, 1.2, 2.4, 3.0, 5.5 };
    constexpr int    randomSeed       = 99;
    constexpr int    beatsWithTempo   = 64;
    constexpr double lowestBeatBpm    = 140.0;
    constexpr double beatBpmSpread    = 20.0;
    constexpr double tickSeconds      = 0.01;     // the player's timer
    constexpr double playSeconds      = 20.0;
    constexpr int    beatsPerBar      = 4;
    constexpr double barLineTolerance = 0.002;    // one 10 ms tick at most past the bar line, at < 1 beat / 10 ms
    constexpr double integralTolerance = 0.001;
    constexpr double oneSecond        = 1.0;
    constexpr double wallAtStart      = 100.0;
    constexpr int    noteSpacingBeats = 2;
    constexpr double noteLengthBeats  = 0.5;
    constexpr int    noteCount        = 5;
    constexpr int    previousEvent    = 1;
}

using namespace SongTimelineTestValues;

namespace
{
    juce::MidiMessage tempoAtBeat (double bpm, double beat)
    {
        return juce::MidiMessage::tempoMetaEvent (juce::roundToInt (microsPerMinute / bpm)).withTimeStamp (beat * ticksPerQuarter);
    }

    SongTempoMap mapOf (const juce::MidiMessageSequence& tempos)
    {
        juce::MidiFile file;
        file.setTicksPerQuarterNote (ticksPerQuarter);
        juce::MidiMessageSequence track (tempos);
        track.addEvent (juce::MidiMessage::noteOn (noteChannel, note, velocity).withTimeStamp (double {}));
        track.addEvent (juce::MidiMessage::noteOff (noteChannel, note).withTimeStamp (lastNoteBeat * static_cast<double> (ticksPerQuarter)));
        file.addTrack (track);
        return SongTempoMap::fromMidiFile (file);
    }

    SongTempoMap twoTempoMap()
    {
        juce::MidiMessageSequence tempos;
        tempos.addEvent (tempoAtBeat (tempo120, double {}));
        tempos.addEvent (tempoAtBeat (tempo60, tempoChangeBeat));
        return mapOf (tempos);
    }

    SongTempoMap everyBeatMap()
    {
        juce::Random random (randomSeed);
        juce::MidiMessageSequence tempos;
        for (int beat {}; beat < beatsWithTempo; ++beat)
            tempos.addEvent (tempoAtBeat (lowestBeatBpm + random.nextDouble() * beatBpmSpread, beat));
        return mapOf (tempos);
    }
}

class SongTimelineTest : public juce::UnitTest
{
public:
    SongTimelineTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        beginTest (referenceRounds);
        {
            juce::MidiMessageSequence tempos;
            tempos.addEvent (tempoAtBeat (averageInput, double {}));
            const auto map = mapOf (tempos);
            expectWithinAbsoluteError (SongTimeline::referenceTempoOf (map), std::round (map.averageTempo()), tolerance);
            const SongTimeline timeline (TempoMode::song, map);
            expectWithinAbsoluteError (timeline.referenceTempo(), std::round (map.averageTempo()), tolerance);
        }

        beginTest (songMoves);
        {
            const auto map = twoTempoMap();
            const SongTimeline timeline (TempoMode::song, map);
            for (const double gridSeconds : gridTimes)
            {
                const double beat = gridSeconds * startTempo / secondsPerMinute;
                expectWithinAbsoluteError (timeline.songTimelineTime (gridSeconds, startTempo),
                                           map.secondsAt (beat) * timeline.referenceTempo() / startTempo, tolerance);
            }
        }

        beginTest (oneTempoSame);
        {
            juce::MidiMessageSequence tempos;
            tempos.addEvent (tempoAtBeat (tempo150, double {}));
            const SongTimeline timeline (TempoMode::song, mapOf (tempos));
            for (const double gridSeconds : gridTimes)
                expectWithinAbsoluteError (timeline.songTimelineTime (gridSeconds, startTempo), gridSeconds, looseTolerance);
        }

        beginTest (fixedUnchanged);
        {
            const SongTimeline timeline (TempoMode::fixed, twoTempoMap());
            for (const double gridSeconds : gridTimes)
                expectWithinAbsoluteError (timeline.songTimelineTime (gridSeconds, startTempo), gridSeconds, tolerance);
        }

        beginTest (keepsPairs);
        {
            const SongTimeline timeline (TempoMode::song, twoTempoMap());
            juce::MidiMessageSequence sequence;
            const double secondsPerBeat = secondsPerMinute / startTempo;
            for (int noteIndex {}; noteIndex < noteCount; ++noteIndex)
            {
                const double onBeat = static_cast<double> (noteIndex * noteSpacingBeats);
                sequence.addEvent (juce::MidiMessage::noteOn (noteChannel, note + noteIndex, velocity).withTimeStamp (onBeat * secondsPerBeat));
                sequence.addEvent (juce::MidiMessage::noteOff (noteChannel, note + noteIndex).withTimeStamp ((onBeat + noteLengthBeats) * secondsPerBeat));
            }
            sequence.updateMatchedPairs();
            timeline.moveToSongTimeline (sequence, startTempo);

            bool ordered = true, paired = true;
            for (int eventIndex {}; eventIndex < sequence.getNumEvents(); ++eventIndex)
            {
                const auto* event = sequence.getEventPointer (eventIndex);
                if (eventIndex > int {})
                    ordered = ordered && sequence.getEventTime (eventIndex - previousEvent) <= event->message.getTimeStamp();
                if (event->message.isNoteOn())
                    paired = paired && event->noteOffObject != nullptr
                          && event->noteOffObject->message.getNoteNumber() == event->message.getNoteNumber()
                          && event->noteOffObject->message.getTimeStamp() > event->message.getTimeStamp();
            }
            expect (ordered);
            expect (paired);
        }

        beginTest (songReading);
        {
            const SongTimeline timeline (TempoMode::song, twoTempoMap());
            const double clockBeats = tempoChangeBeat + noteLengthBeats;
            const auto reading = timeline.readingAt (clockBeats, liveTempo);
            const double songSeconds = clockBeats * secondsPerMinute / timeline.referenceTempo();
            expectWithinAbsoluteError (reading.songSeconds, songSeconds, tolerance);
            expectWithinAbsoluteError (reading.beat, timeline.tempoMap().beatAt (songSeconds), tolerance);
            expectWithinAbsoluteError (reading.rate, liveTempo / timeline.referenceTempo(), tolerance);
        }

        beginTest (fixedReading);
        {
            const auto map = everyBeatMap();
            const SongTimeline timeline (TempoMode::fixed, map);
            const double clockBeats = tempoChangeBeat + noteLengthBeats;
            const auto reading = timeline.readingAt (clockBeats, liveTempo);
            expectWithinAbsoluteError (reading.beat, clockBeats, tolerance);
            expectWithinAbsoluteError (reading.songSeconds, map.barSmoothedSecondsAt (clockBeats), tolerance);
            const double barTempo = secondsPerMinute / map.barSmoothedSecondsPerBeat (clockBeats);
            expectWithinAbsoluteError (reading.rate, liveTempo / barTempo, tolerance);
        }

        beginTest (fixedFollows);
        {
            const auto map = everyBeatMap();
            const SongTimeline timeline (TempoMode::fixed, map);
            TempoClock clock;
            clock.setTempo (startTempo);
            clock.restart();
            clock.setTempo (liveTempo);

            double integrated {};
            double worstBarLineError {};
            double worstIntegralError {};
            int nextBar {};
            auto previous = timeline.readingAt (clock.beats(), clock.getTempo());
            for (double played {}; played < playSeconds; played += tickSeconds)
            {
                clock.advance (tickSeconds);
                const auto reading = timeline.readingAt (clock.beats(), clock.getTempo());
                integrated += previous.rate * tickSeconds;
                worstIntegralError = std::max (worstIntegralError, std::abs (integrated - reading.songSeconds));
                previous = reading;
                integrated = reading.songSeconds;   // the next tick is measured from the published position

                const double barLine = static_cast<double> (nextBar * beatsPerBar);
                if (clock.beats() >= barLine)
                {
                    worstBarLineError = std::max (worstBarLineError,
                                                  std::abs (reading.songSeconds - map.secondsAt (clock.beats())));
                    ++nextBar;
                }
            }
            expectGreaterThan (nextBar, beatsPerBar);
            expectLessThan (worstBarLineError, barLineTolerance);
            expectLessThan (worstIntegralError, integralTolerance);
        }

        beginTest (shareAfterStart);
        {
            SongClockShare share;
            const auto before = share.read();
            expect (! before.playing);
            share.start (double {}, wallAtStart, oneSecond);
            const auto started = share.read();
            expect (started.playing);
            expect (started.generation != before.generation);
            expectWithinAbsoluteError (started.songSecondsAt (wallAtStart), double {}, tolerance);
        }

        beginTest (shareKeepsPlace);
        {
            const SongTimeline timeline (TempoMode::song, twoTempoMap());
            TempoClock clock;
            clock.setTempo (timeline.referenceTempo());
            clock.restart();
            SongClockShare share;
            auto reading = timeline.readingAt (clock.beats(), clock.getTempo());
            share.start (reading.songSeconds, wallAtStart, reading.rate);

            clock.advance (oneSecond);
            reading = timeline.readingAt (clock.beats(), clock.getTempo());
            share.update (reading.songSeconds, wallAtStart + oneSecond, reading.rate);
            expectWithinAbsoluteError (share.read().songSeconds, oneSecond, tolerance);   // at the reference tempo: real time
            expectWithinAbsoluteError (share.read().rate, oneSecond, tolerance);

            const auto generation = share.read().generation;
            clock.setTempo (tempo180);
            reading = timeline.readingAt (clock.beats(), clock.getTempo());
            share.update (reading.songSeconds, wallAtStart + oneSecond, reading.rate);
            expectWithinAbsoluteError (share.read().songSeconds, oneSecond, tolerance);   // no jump at the change
            expectWithinAbsoluteError (share.read().rate, tempo180 / timeline.referenceTempo(), tolerance);
            expectEquals (share.read().generation, generation);
        }

        beginTest (shareAfterStop);
        {
            SongClockShare share;
            share.start (double {}, wallAtStart, oneSecond);
            share.update (oneSecond, wallAtStart + oneSecond, oneSecond);
            share.stop();
            const auto stopped = share.read();
            expect (! stopped.playing);
            expectWithinAbsoluteError (stopped.songSeconds, oneSecond, tolerance);
        }
    }
};

static SongTimelineTest songTimelineTest;
