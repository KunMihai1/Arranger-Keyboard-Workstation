#include "SongTempoMap.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr double secondsPerMinute = 60.0;
    constexpr double noTempo          = 0.0;
    constexpr int    noTicks          = 0;   // juce::MidiFile::getTimeFormat: a SMPTE file's is negative

    struct TempoChange
    {
        double beat {};
        double secondsPerBeat {};
    };
}

SongTempoMap::SongTempoMap()
{
    segments.push_back ({ double {}, double {}, secondsPerMinute / defaultTempoBpm });
}

SongTempoMap SongTempoMap::fromMidiFile (const juce::MidiFile& fileInTicks)
{
    SongTempoMap map;
    const int ticksPerQuarter = fileInTicks.getTimeFormat();
    if (ticksPerQuarter <= noTicks)
        return map;

    std::vector<TempoChange> changes;
    double lastTick {};
    for (int trackIndex {}; trackIndex < fileInTicks.getNumTracks(); ++trackIndex)
    {
        const auto* track = fileInTicks.getTrack (trackIndex);
        if (track == nullptr)
            continue;
        for (int eventIndex {}; eventIndex < track->getNumEvents(); ++eventIndex)
        {
            const auto& message = track->getEventPointer (eventIndex)->message;
            lastTick = std::max (lastTick, message.getTimeStamp());
            if (message.isTempoMetaEvent() && message.getTempoSecondsPerQuarterNote() > noTempo)
                changes.push_back ({ message.getTimeStamp() / ticksPerQuarter, message.getTempoSecondsPerQuarterNote() });
        }
    }

    // In time order; at one beat the last event (in track order) wins.
    std::stable_sort (changes.begin(), changes.end(), [] (const TempoChange& first, const TempoChange& second) { return first.beat < second.beat; });

    map.length = lastTick / ticksPerQuarter;

    // MIDI: 120 BPM until the first tempo event (the default segment at beat 0 is replaced by one there).
    for (const auto& change : changes)
    {
        if (map.segments.back().startBeat == change.beat)
        {
            map.segments.back().secondsPerBeat = change.secondsPerBeat;
            continue;
        }
        const auto& previous = map.segments.back();
        const double startSeconds = previous.startSeconds + (change.beat - previous.startBeat) * previous.secondsPerBeat;
        map.segments.push_back ({ change.beat, startSeconds, change.secondsPerBeat });
    }
    return map;
}

const SongTempoMap::Segment& SongTempoMap::segmentForBeat (double beat) const
{
    const auto after = std::upper_bound (segments.begin(), segments.end(), beat,
                                         [] (double value, const Segment& segment) { return value < segment.startBeat; });
    return after == segments.begin() ? segments.front() : *std::prev (after);
}

const SongTempoMap::Segment& SongTempoMap::segmentForSeconds (double seconds) const
{
    const auto after = std::upper_bound (segments.begin(), segments.end(), seconds,
                                         [] (double value, const Segment& segment) { return value < segment.startSeconds; });
    return after == segments.begin() ? segments.front() : *std::prev (after);
}

double SongTempoMap::secondsAt (double beat) const
{
    const auto& segment = segmentForBeat (beat);
    return segment.startSeconds + (beat - segment.startBeat) * segment.secondsPerBeat;
}

double SongTempoMap::beatAt (double seconds) const
{
    const auto& segment = segmentForSeconds (seconds);
    return segment.startBeat + (seconds - segment.startSeconds) / segment.secondsPerBeat;
}

double SongTempoMap::tempoAt (double beat) const
{
    return secondsPerMinute / segmentForBeat (beat).secondsPerBeat;
}

double SongTempoMap::averageTempo() const
{
    const double duration = secondsAt (length);
    if (length <= double {} || duration <= double {})
        return tempoAt (double {});
    return length * secondsPerMinute / duration;
}

double SongTempoMap::barSmoothedSecondsAt (double beat) const
{
    if (beat < double {})
        return secondsAt (beat);
    const double barStart = std::floor (beat / beatsPerBar) * beatsPerBar;
    return secondsAt (barStart) + (beat - barStart) * barSmoothedSecondsPerBeat (beat);
}

double SongTempoMap::barSmoothedSecondsPerBeat (double beat) const
{
    if (beat < double {})
        return segmentForBeat (beat).secondsPerBeat;
    const double barStart = std::floor (beat / beatsPerBar) * beatsPerBar;
    return (secondsAt (barStart + beatsPerBar) - secondsAt (barStart)) / beatsPerBar;
}
