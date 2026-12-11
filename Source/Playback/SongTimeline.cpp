#include "SongTimeline.h"

#include <cmath>

SongTimeline::SongTimeline (TempoMode newTempoMode, SongTempoMap songTempoMap)
    : tempoMode (newTempoMode), map (std::move (songTempoMap)), reference (referenceTempoOf (map))
{
}

double SongTimeline::referenceTempoOf (const SongTempoMap& songTempoMap)
{
    return std::round (songTempoMap.averageTempo() / tempoStepBpm) * tempoStepBpm;
}

SongClockReading SongTimeline::readingAt (double clockBeats, double liveTempoBpm) const
{
    if (tempoMode == TempoMode::song)
    {
        const double songSeconds = clockBeats * secondsPerMinute / reference;
        return { songSeconds, map.beatAt (songSeconds), liveTempoBpm / reference };
    }

    const double liveBeatsPerSecond = liveTempoBpm / secondsPerMinute;
    return { map.barSmoothedSecondsAt (clockBeats), clockBeats, liveBeatsPerSecond * map.barSmoothedSecondsPerBeat (clockBeats) };
}

double SongTimeline::songTimelineTime (double gridSeconds, double startTempoBpm) const
{
    if (tempoMode != TempoMode::song)
        return gridSeconds;
    const double beat = gridSeconds * startTempoBpm / secondsPerMinute;
    return map.secondsAt (beat) * reference / startTempoBpm;
}

void SongTimeline::moveToSongTimeline (juce::MidiMessageSequence& sequence, double startTempoBpm) const
{
    if (tempoMode != TempoMode::song)
        return;
    for (int eventIndex {}; eventIndex < sequence.getNumEvents(); ++eventIndex)
    {
        auto& message = sequence.getEventPointer (eventIndex)->message;
        message.setTimeStamp (songTimelineTime (message.getTimeStamp(), startTempoBpm));
    }
}
