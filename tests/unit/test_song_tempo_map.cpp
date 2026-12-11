#include <JuceHeader.h>
#include "Playback/SongTempoMap.h"

/*  A song's tempo map (spec 2026-12-11-voice-track, section 2): the MIDI file's own tempo events turn beats into the
    recording's seconds and back. yt2midi writes a tempo on every beat (all in track 0), with a squeezed pickup
    (1800 BPM) when the song starts mid-bar; the app used to read only the first tempo. */
namespace SongTempoMapTestValues
{
    const juce::String testName     = "Song tempo map";
    const juce::String testCategory = "Unit";

    const juce::String oneTempo        = "one tempo: beats and seconds are a straight line";
    const juce::String twoTempos       = "two tempos: seconds add up segment by segment";
    const juce::String everyBeat       = "a tempo on every beat: seconds -> beat -> seconds round-trips within 1 us";
    const juce::String pickupTempo     = "a squeezed pickup (1800 BPM) is just a short first segment";
    const juce::String noTempo         = "no tempo event: 120 BPM";
    const juce::String otherTrack      = "tempo events outside track 0 count too";
    const juce::String averageTempo    = "average tempo = the song's beats over its duration";
    const juce::String barSmoothed     = "bar-smoothed seconds: exact on the bar lines, a straight line inside a bar";
    const juce::String smpteFile       = "a SMPTE-timed file has no beats: 120 BPM";
    const juce::String constantFlag    = "one tempo has no tempo changes; two have";

    constexpr int    ticksPerQuarter   = 480;
    constexpr double microsPerMinute   = 60000000.0;
    constexpr double secondsPerMinute  = 60.0;
    constexpr double tempo120          = 120.0;
    constexpr double tempo60           = 60.0;
    constexpr double pickupBpm         = 1800.0;
    constexpr double songBpm           = 160.0;
    constexpr double lowestBeatBpm     = 140.0;
    constexpr double beatBpmSpread     = 20.0;
    constexpr int    beatsWithTempo    = 400;
    constexpr int    pickupBeats       = 3;
    constexpr int    tempoChangeBeat   = 4;
    constexpr int    lastNoteBeat      = 8;
    constexpr int    tempoTrack        = 0;
    constexpr int    noteTrackIndex    = 1;
    constexpr int    laterTempoTrack   = 2;
    constexpr int    noteChannel       = 1;
    constexpr double insideBarBeats    = 1.5;
    constexpr int    note              = 60;
    constexpr juce::uint8 velocity     = 100;
    constexpr double microsecond       = 1.0e-6;
    constexpr double tightTolerance    = 1.0e-9;
    constexpr int    randomSeed        = 1234;
    constexpr int    roundTripPoints   = 1000;
    constexpr int    beatsPerBar       = 4;
    constexpr double quarterBeat       = 0.25;
    constexpr double testBeats[]       = { 0.0, 1.0, 2.5, 4.0, 7.25 };
    constexpr int    smpteFramesPerSecond = 25;
    constexpr int    smpteSubframes       = 40;
    constexpr int    firstBar          = 1;
    constexpr int    barCount          = 20;
}

using namespace SongTempoMapTestValues;

namespace
{
    juce::MidiMessage tempoAtTick (double bpm, double tick)
    {
        return juce::MidiMessage::tempoMetaEvent (juce::roundToInt (microsPerMinute / bpm)).withTimeStamp (tick);
    }

    double ticksAt (double beat) { return beat * ticksPerQuarter; }

    /** A file with the given tempo track and one note ending at lastNoteBeat. */
    juce::MidiFile songFile (const juce::MidiMessageSequence& tempoEvents, int tempoTrackIndex = tempoTrack)
    {
        juce::MidiFile file;
        file.setTicksPerQuarterNote (ticksPerQuarter);
        juce::MidiMessageSequence notes;
        notes.addEvent (juce::MidiMessage::noteOn (noteChannel, note, velocity).withTimeStamp (ticksAt (double {})));
        notes.addEvent (juce::MidiMessage::noteOff (noteChannel, note).withTimeStamp (ticksAt (lastNoteBeat)));
        if (tempoTrackIndex == tempoTrack)
        {
            file.addTrack (tempoEvents);
            file.addTrack (notes);
        }
        else
        {
            file.addTrack (juce::MidiMessageSequence {});
            file.addTrack (notes);
            file.addTrack (tempoEvents);
        }
        return file;
    }
}

class SongTempoMapTest : public juce::UnitTest
{
public:
    SongTempoMapTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        beginTest (oneTempo);
        {
            juce::MidiMessageSequence tempos;
            tempos.addEvent (tempoAtTick (tempo120, double {}));
            const auto map = SongTempoMap::fromMidiFile (songFile (tempos));
            for (const double beat : testBeats)
            {
                expectWithinAbsoluteError (map.secondsAt (beat), beat * secondsPerMinute / tempo120, tightTolerance);
                expectWithinAbsoluteError (map.beatAt (beat * secondsPerMinute / tempo120), beat, tightTolerance);
            }
            expectWithinAbsoluteError (map.tempoAt (lastNoteBeat), tempo120, tightTolerance);
        }

        beginTest (twoTempos);
        {
            juce::MidiMessageSequence tempos;
            tempos.addEvent (tempoAtTick (tempo120, double {}));
            tempos.addEvent (tempoAtTick (tempo60, ticksAt (tempoChangeBeat)));
            const auto map = SongTempoMap::fromMidiFile (songFile (tempos));
            const double atChange = tempoChangeBeat * secondsPerMinute / tempo120;
            const double laterBeat = tempoChangeBeat + insideBarBeats;
            const double later = atChange + (laterBeat - tempoChangeBeat) * secondsPerMinute / tempo60;
            expectWithinAbsoluteError (map.secondsAt (tempoChangeBeat), atChange, tightTolerance);
            expectWithinAbsoluteError (map.secondsAt (laterBeat), later, tightTolerance);
            expectWithinAbsoluteError (map.beatAt (later), laterBeat, tightTolerance);
            expectWithinAbsoluteError (map.tempoAt (laterBeat), tempo60, tightTolerance);
        }

        beginTest (everyBeat);
        {
            juce::Random random (randomSeed);
            juce::MidiMessageSequence tempos;
            double expectedSeconds {};
            std::vector<double> secondsAtBeat;
            for (int beat {}; beat < beatsWithTempo; ++beat)
            {
                const double bpm = lowestBeatBpm + random.nextDouble() * beatBpmSpread;
                tempos.addEvent (tempoAtTick (bpm, ticksAt (beat)));
                secondsAtBeat.push_back (expectedSeconds);
                // The file stores whole microseconds per quarter: the map must use the same rounded value.
                expectedSeconds += juce::roundToInt (microsPerMinute / bpm) * microsecond;
            }
            const auto map = SongTempoMap::fromMidiFile (songFile (tempos));
            bool exactOnBeats = true;
            for (int beat {}; beat < beatsWithTempo; ++beat)
                exactOnBeats = exactOnBeats && std::abs (map.secondsAt (beat) - secondsAtBeat[static_cast<size_t> (beat)]) < microsecond;
            expect (exactOnBeats);

            double worst {};
            for (int point {}; point < roundTripPoints; ++point)
            {
                const double seconds = random.nextDouble() * expectedSeconds;
                worst = std::max (worst, std::abs (map.secondsAt (map.beatAt (seconds)) - seconds));
            }
            expectLessThan (worst, microsecond);
        }

        beginTest (pickupTempo);
        {
            juce::MidiMessageSequence tempos;
            tempos.addEvent (tempoAtTick (pickupBpm, double {}));
            tempos.addEvent (tempoAtTick (songBpm, ticksAt (pickupBeats)));
            const auto map = SongTempoMap::fromMidiFile (songFile (tempos));
            // The file stores whole microseconds per quarter (1800 BPM: 33 333 us), as yt2midi's files do.
            const double pickupSecondsPerBeat = juce::roundToInt (microsPerMinute / pickupBpm) * microsecond;
            const double songSecondsPerBeat = juce::roundToInt (microsPerMinute / songBpm) * microsecond;
            const double pickupSeconds = pickupBeats * pickupSecondsPerBeat;
            expectWithinAbsoluteError (map.secondsAt (pickupBeats), pickupSeconds, tightTolerance);
            expectWithinAbsoluteError (map.secondsAt (pickupBeats + quarterBeat),
                                       pickupSeconds + quarterBeat * songSecondsPerBeat, tightTolerance);
            expectWithinAbsoluteError (map.beatAt (pickupSeconds), static_cast<double> (pickupBeats), tightTolerance);
        }

        beginTest (noTempo);
        {
            const auto map = SongTempoMap::fromMidiFile (songFile ({}));
            expectWithinAbsoluteError (map.tempoAt (double {}), SongTempoMap::defaultTempoBpm, tightTolerance);
            expectWithinAbsoluteError (map.secondsAt (tempoChangeBeat), tempoChangeBeat * secondsPerMinute / SongTempoMap::defaultTempoBpm, tightTolerance);
            const SongTempoMap empty;
            expectWithinAbsoluteError (empty.beatAt (secondsPerMinute), SongTempoMap::defaultTempoBpm, tightTolerance);
        }

        beginTest (otherTrack);
        {
            juce::MidiMessageSequence tempos;
            tempos.addEvent (tempoAtTick (tempo60, double {}));
            const auto map = SongTempoMap::fromMidiFile (songFile (tempos, laterTempoTrack));
            expectWithinAbsoluteError (map.tempoAt (double {}), tempo60, tightTolerance);
        }

        beginTest (averageTempo);
        {
            juce::MidiMessageSequence tempos;
            tempos.addEvent (tempoAtTick (tempo120, double {}));
            tempos.addEvent (tempoAtTick (tempo60, ticksAt (tempoChangeBeat)));
            const auto map = SongTempoMap::fromMidiFile (songFile (tempos));
            expectWithinAbsoluteError (map.lengthBeats(), static_cast<double> (lastNoteBeat), tightTolerance);
            const double duration = map.secondsAt (lastNoteBeat);
            expectWithinAbsoluteError (map.averageTempo(), lastNoteBeat * secondsPerMinute / duration, tightTolerance);
        }

        beginTest (barSmoothed);
        {
            juce::Random random (randomSeed);
            juce::MidiMessageSequence tempos;
            for (int beat {}; beat < beatsWithTempo; ++beat)
                tempos.addEvent (tempoAtTick (lowestBeatBpm + random.nextDouble() * beatBpmSpread, ticksAt (beat)));
            const auto map = SongTempoMap::fromMidiFile (songFile (tempos));
            for (int bar = firstBar; bar < barCount; ++bar)
            {
                const double barLine = static_cast<double> (bar * beatsPerBar);
                const double nextBarLine = barLine + beatsPerBar;
                expectWithinAbsoluteError (map.barSmoothedSecondsAt (barLine), map.secondsAt (barLine), tightTolerance);
                const double barSecondsPerBeat = (map.secondsAt (nextBarLine) - map.secondsAt (barLine)) / beatsPerBar;
                expectWithinAbsoluteError (map.barSmoothedSecondsAt (barLine + insideBarBeats),
                                           map.secondsAt (barLine) + insideBarBeats * barSecondsPerBeat, tightTolerance);
                expectWithinAbsoluteError (map.barSmoothedSecondsPerBeat (barLine + quarterBeat), barSecondsPerBeat, tightTolerance);
            }
        }

        beginTest (smpteFile);
        {
            juce::MidiFile file;
            file.setSmpteTimeFormat (smpteFramesPerSecond, smpteSubframes);
            juce::MidiMessageSequence tempos;
            tempos.addEvent (tempoAtTick (tempo60, double {}));
            file.addTrack (tempos);
            const auto map = SongTempoMap::fromMidiFile (file);
            expectWithinAbsoluteError (map.tempoAt (double {}), SongTempoMap::defaultTempoBpm, tightTolerance);
        }

        beginTest (constantFlag);
        {
            juce::MidiMessageSequence one, two;
            one.addEvent (tempoAtTick (tempo120, double {}));
            two.addEvent (tempoAtTick (tempo120, double {}));
            two.addEvent (tempoAtTick (tempo60, ticksAt (tempoChangeBeat)));
            expect (! SongTempoMap::fromMidiFile (songFile (one)).hasTempoChanges());
            expect (SongTempoMap::fromMidiFile (songFile (two)).hasTempoChanges());
        }
    }
};

static SongTempoMapTest songTempoMapTest;
