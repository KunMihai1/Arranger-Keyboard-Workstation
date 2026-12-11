#pragma once

#include <JuceHeader.h>
#include <vector>

/**
    A song's tempo map, from its MIDI file: beats (quarter notes from tick 0) <-> seconds of the original recording
    (spec 2026-12-11-voice-track, section 2). yt2midi writes a tempo on every beat so that each beat lands on the
    recording's beat and tick 0 = audio sample 0.

    Tempo events are taken from every track. No tempo event (or a SMPTE-timed file) gives 120 BPM. Before beat 0 and
    after the last tempo the nearest tempo continues. Pure: no I/O, any thread once built.
*/
class SongTempoMap
{
public:
    static constexpr double defaultTempoBpm = 120.0;
    static constexpr int    beatsPerBar     = 4;   // yt2midi pads the pickup to a whole bar, so tick 0 is a bar line

    /** 120 BPM, no length. */
    SongTempoMap();

    /** From a file whose time stamps are still in ticks (as juce::MidiFile::readFrom leaves them). */
    static SongTempoMap fromMidiFile (const juce::MidiFile& fileInTicks);

    double secondsAt (double beat) const;
    double beatAt (double seconds) const;
    /** The file's tempo at this beat, in BPM. */
    double tempoAt (double beat) const;

    /** The song's length: its last event, in beats. */
    double lengthBeats() const { return length; }
    /** The song's beats over its duration, in BPM (the first tempo for a song with no length). */
    double averageTempo() const;
    bool hasTempoChanges() const { return segments.size() > oneSegment; }

    /** Seconds on a line drawn through the bar lines' real times: exact at each bar line, an even tempo inside the
        bar. Fixed tempo mode warps the voice by this, so the 20 ms beat noise of yt2midi's beats is not heard. */
    double barSmoothedSecondsAt (double beat) const;
    /** Its slope: seconds per beat inside the bar holding this beat. */
    double barSmoothedSecondsPerBeat (double beat) const;

private:
    static constexpr size_t oneSegment = 1;

    struct Segment
    {
        double startBeat {};
        double startSeconds {};
        double secondsPerBeat {};
    };

    const Segment& segmentForBeat (double beat) const;
    const Segment& segmentForSeconds (double seconds) const;

    std::vector<Segment> segments;   // never empty, sorted, the first starts at beat 0
    double length {};
};
