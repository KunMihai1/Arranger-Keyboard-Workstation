#pragma once

#include "SongTempoMap.h"

/** How a style plays a song's MIDI (spec 2026-12-11-voice-track, section 2; persisted per style). */
enum class TempoMode
{
    fixed,   ///< a straight beat grid at the knob's BPM (as before); the voice is warped to the grid
    song     ///< the recording's own timing; one rate (knob / song average) scales MIDI and voice alike
};

/** Where the player is on the song: what the beat bar shows and what the voice must play. */
struct SongClockReading
{
    double songSeconds {};   ///< time in the original recording (= time in the voice's audio file)
    double beat {};          ///< the song's beat there
    double rate {};          ///< song seconds per wall-clock second at this moment
};

/**
    The link between the track player's clock and the song's own timeline (spec 2026-12-11-voice-track, 4.2).

    The player's TempoClock counts the sequences' own beats (clockBeats) at the start tempo; in Song mode the
    sequences were moved onto the song's timeline first (moveToSongTimeline), so a clock beat there is a song second
    x referenceTempo / 60. Pure.
*/
class SongTimeline
{
public:
    static constexpr double secondsPerMinute = 60.0;
    static constexpr double tempoStepBpm     = 1.0;   // the tempo knob's step: the reference tempo is a whole BPM

    /** Fixed mode on a 120 BPM map: what a style without a song plays (as before). */
    SongTimeline() = default;
    SongTimeline (TempoMode tempoMode, SongTempoMap songTempoMap);

    /** The song's average tempo on the knob's step: at that knob value a Song-mode song plays at its own speed. */
    static double referenceTempoOf (const SongTempoMap& songTempoMap);

    TempoMode mode() const                 { return tempoMode; }
    double referenceTempo() const          { return reference; }
    const SongTempoMap& tempoMap() const   { return map; }

    /** From TempoClock::beats() and the live tempo. Fixed: the grid's beat, the bar-smoothed song time there and the
        rate that keeps a voice on the grid. Song: song time = clockBeats x 60 / reference, rate = live / reference. */
    SongClockReading readingAt (double clockBeats, double liveTempoBpm) const;

    /** Song mode: a time on the grid built for startTempoBpm -> the same musical moment on the song's own timeline,
        still at startTempoBpm. Fixed: unchanged. */
    double songTimelineTime (double gridSeconds, double startTempoBpm) const;

    /** Song mode: moves every event of a sequence built on the grid (notes page edits already applied) onto the
        song's timeline. The map only grows, so the order and the note-on / note-off pairs stay. Fixed: unchanged. */
    void moveToSongTimeline (juce::MidiMessageSequence& sequence, double startTempoBpm) const;

private:
    TempoMode    tempoMode = TempoMode::fixed;
    SongTempoMap map;
    double       reference = SongTempoMap::defaultTempoBpm;
};
