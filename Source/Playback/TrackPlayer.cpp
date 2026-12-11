/*
  ==============================================================================

    trackPlayer.cpp
    Created: 7 Jul 2025 9:02:50pm
    Author:  Kisuke

  ==============================================================================
*/

#include "TrackPlayer.h"

namespace
{
    constexpr int    lowestMidiChannel  = 1;
    constexpr int    highestMidiChannel = 16;
    constexpr int    channelVolumeCC    = 7;
    constexpr int    expressionCC       = 11;
    constexpr int    sustainCC          = 64;
    constexpr int    controllerOff      = 0;
    constexpr int    controllerFull     = 127;
    constexpr int    pitchWheelCentre   = 8192;  // no bend
    constexpr int    timerIntervalMs    = 10;
    constexpr double noTime             = 0.0;
    constexpr int    oneSequence        = 1;     // size() - oneSequence is the newest index
    constexpr int    halves             = 2;     // binary search midpoint
    constexpr int    oneEvent           = 1;
    constexpr int    noChannel          = 0;     // juce: getChannel() of a non-channel (meta / sysex) message

    /** The channel the style panel built the track's sequence on: its strip's channel, where the SFZ engine
        loaded the strip's instrument. */
    int sequenceChannel (const TrackEntry& entry)
    {
        for (int eventIndex {}; eventIndex < entry.sequence.getNumEvents(); ++eventIndex)
            if (const int channel = entry.sequence.getEventPointer (eventIndex)->message.getChannel(); channel != noChannel)
                return channel;
        return noChannel;
    }
}

juce::MidiMessageSequence TrackPlayback::playableEvents (const juce::MidiMessageSequence& sequence)
{
    juce::MidiMessageSequence playable;
    for (int eventIndex {}; eventIndex < sequence.getNumEvents(); ++eventIndex)
    {
        const auto& msg = sequence.getEventPointer (eventIndex)->message;
        const bool isChannelMessage = msg.getChannel() != noChannel;   // meta and sysex events have none
        const bool stripOwnsIt = msg.isProgramChange()
                              || (msg.isController() && msg.getControllerNumber() == channelVolumeCC);
        if (isChannelMessage && ! stripOwnsIt)
            playable.addEvent (msg);
    }
    playable.updateMatchedPairs();
    return playable;
}

MultipleTrackPlayer::MultipleTrackPlayer(std::weak_ptr<juce::MidiOutput> out): outputDevice{out}
{
    clock.setTempo(defaultBpm);

}

void MultipleTrackPlayer::setTracks(const std::vector<TrackEntry>& newTracks)
{
    currentTracks = newTracks;
    tracks.clear();
    filteredSequences.clear();  // Clear old sequences first

    const double startupDelay = 0.05;  // 50 ms delay before starting playback

    for (auto& trackEntry : newTracks)
    {
        // The events keep the channel the style panel gave them (the strip's).
        juce::MidiMessageSequence filteredSeq = TrackPlayback::playableEvents (trackEntry.sequence);

        //apply small startup delay, not in the same for so it's safer glitch wise because of pairs note on-note off
        if (filteredSeq.getNumEvents() > int {})
        {
            /*
            for (int e = 0; e < filteredSeq.getNumEvents(); ++e)
            {
                auto* event = filteredSeq.getEventPointer(e);
                juce::MidiMessage shiftedMsg = event->message;
                shiftedMsg.setTimeStamp(shiftedMsg.getTimeStamp() + startupDelay);
                filteredSeq.getEventPointer(e)->message = shiftedMsg;
            }
            */

            filteredSequences.push_back(filteredSeq);
            int newIndex = static_cast<int>(filteredSequences.size()) - oneSequence;
            tracks.push_back(TrackPlaybackData{ newIndex, {} });
            
        }
    }
}

void MultipleTrackPlayer::setCurrentBPM(double newBPM)
{
    clock.setTempo(newBPM);
}

void MultipleTrackPlayer::stop(bool shouldModify)
{
    stopTimer();

    if (onElapsedUpdate)
    {
        juce::MessageManager::callAsync([this, alive = std::weak_ptr<bool> (liveness)]() {
            if (alive.expired()) return;
            onElapsedUpdate(noTime);
            });
    }

    if (auto share = std::atomic_load (&songClock))
        share->stop();   // the voice fades out with the notes

    for (int channel = lowestMidiChannel; channel <= highestMidiChannel; ++channel)
        send (juce::MidiMessage::allNotesOff (channel));

    // The controllers a file moves, back to rest on the tracks' channels: a stop mid-bend or with the pedal down must
    // not leave a channel bent, sustaining or quiet for the next play. The hands' channels are left alone (the
    // Effects page owns their expression).
    for (const auto& track : currentTracks)
        if (const int channel = sequenceChannel (track); channel != noChannel)
        {
            send (juce::MidiMessage::pitchWheel (channel, pitchWheelCentre));
            send (juce::MidiMessage::controllerEvent (channel, sustainCC, controllerOff));
            send (juce::MidiMessage::controllerEvent (channel, expressionCC, controllerFull));
        }

    if (shouldModify)
    {
        trackPlayerModifyObjectsSubjects.notifyChangeStatesOfObjects();
        if (onStopTriggerClickFromPlayer)
            onStopTriggerClickFromPlayer();
    }
}

void MultipleTrackPlayer::start()
{

    lastTickSeconds = SongClockShare::nowSeconds();
    clock.restart();   // the tracks were scaled for the tempo set now
    if (auto share = std::atomic_load (&songClock))
    {
        const auto reading = songTimeline.readingAt (clock.beats(), clock.getTempo());
        share->start (reading.songSeconds, lastTickSeconds, reading.rate);   // a new generation: the voice seeks here
    }

    for (auto& track : tracks)
        track.nextEventIndex = {};


    trackPlayerModifyObjectsSubjects.notifyChangeStatesOfObjects();
    startTimer(timerIntervalMs);
}

void MultipleTrackPlayer::setSongTimeline (const SongTimeline& timeline)
{
    songTimeline = timeline;
}

void MultipleTrackPlayer::setSongClock (std::shared_ptr<SongClockShare> share)
{
    std::atomic_store (&songClock, std::move (share));
}

void MultipleTrackPlayer::updatePlaybackSettings(int channel, int newVolume, int newInstrument)
{
    // Both outputs, as the timer sends the notes: MIDI out and the internal SFZ engine (onMidiMessage). Before, only
    // MIDI out got them, so with the SFZ engine a strip's fader did nothing (owner, 2026-12-02).
    if (newInstrument != TrackEntryDefaults::keepCurrent && channel != drumChannel)
        send (juce::MidiMessage::programChange (channel, newInstrument));

    if (newVolume != TrackEntryDefaults::keepCurrent)
        send (juce::MidiMessage::controllerEvent (channel, channelVolumeCC, newVolume));
}

void MultipleTrackPlayer::send (const juce::MidiMessage& message)
{
    if (auto sharedPtrDev = outputDevice.lock())
        sharedPtrDev->sendMessageNow (message);
    if (onMidiMessage)
        onMidiMessage (message);
}

MultipleTrackPlayer::~MultipleTrackPlayer()
{
    // JUCE: a HighResolutionTimer must be stopped in the derived destructor; otherwise a tick can still run
    // (and post) while this player's members are being destroyed.
    stopTimer();
    if (auto share = std::atomic_load (&songClock))
        share->stop();   // a style removed while playing: the voice must not play on alone
}

int MultipleTrackPlayer::findNextEventIndex(const juce::MidiMessageSequence& seq, double currentTime)
{
    int left {};
    int right = seq.getNumEvents() - oneEvent;
    int result = seq.getNumEvents();

    while (left <= right)
    {
        int mid = (left + right) / halves;
        if (seq.getEventPointer(mid)->message.getTimeStamp() >= currentTime)
        {
            result = mid;
            right = mid - oneEvent;
        }
        else
        {
            left = mid + oneEvent;
        }
    }

    return result;
}

void MultipleTrackPlayer::syncPlaybackSettings()
{
    for (int trackIndex {}; trackIndex < currentTracks.size(); trackIndex++)
    {
        auto& track = currentTracks[trackIndex];
        const int channel = sequenceChannel(track);   // where its notes play
        if (channel == noChannel)
            continue;   // nothing to play
        int instrument = track.instrumentAssociated;
        int volume = static_cast<int>(track.volumeAssociated);
        updatePlaybackSettings(channel, volume, instrument);
    }
}

void MultipleTrackPlayer::setDeviceOutputTrackPlayer(std::weak_ptr<juce::MidiOutput> newOutput)
{
    this->outputDevice = newOutput;
}

void MultipleTrackPlayer::setTimeSignatureDenominator(int newDenominator)
{
    this->timeSignatureDenominator = newDenominator;
}

void MultipleTrackPlayer::setTimeSignatureNumerator(int newNumerator)
{
    this->timeSignatureNumerator = newNumerator;
}

void MultipleTrackPlayer::setLastSectionUsed(const StyleSection& section)
{
    this->lastStyleSectionUsed = section;
    sectionApplied = false;
}

void MultipleTrackPlayer::resetLastSectionUsed()
{
    this->lastStyleSectionUsed.reset();
}

void MultipleTrackPlayer::addSubjectTrackPlayerListener(TrackPlayerListener* listener)
{
    trackPlayerSubjects.addListener(listener);
}

void MultipleTrackPlayer::addSubjectTrackPlayerModifyListener(TrackPlayerListenerModifyStateObjects* listener)
{
    trackPlayerModifyObjectsSubjects.addListener(listener);
}

void MultipleTrackPlayer::removeSubjectTrackPlayerListener(TrackPlayerListener* listener)
{
    trackPlayerSubjects.removeListener(listener);
}

void MultipleTrackPlayer::removeSubjectTrackPlayerModifyListener(TrackPlayerListenerModifyStateObjects* listener)
{
    trackPlayerModifyObjectsSubjects.removeListener(listener);
}


void MultipleTrackPlayer::hiResTimerCallback()
{
    auto midiOut = outputDevice.lock();
    const bool hasMidiOut = midiOut != nullptr;
    const bool hasInjectCallback = bool(onMidiMessage);

    if (!hasMidiOut && !hasInjectCallback)
    {
        stop();
        return;
    }

    double now = SongClockShare::nowSeconds();
    const double elapsed = clock.advance(now - lastTickSeconds);   // sequence seconds, at the live tempo
    lastTickSeconds = now;

    // The song's beat (Song mode: the recording's own beats) and where the voice must be.
    const auto reading = songTimeline.readingAt (clock.beats(), clock.getTempo());
    if (auto share = std::atomic_load (&songClock))
        share->update (reading.songSeconds, now, reading.rate);

    const double beatsElapsed = reading.beat;
    // The notes page shows the grid sequence: in Song mode, the grid time of the song's beat.
    const double gridElapsed = songTimeline.mode() == TempoMode::song ? reading.beat * TempoClock::secondsPerMinute / clock.startTempo()
                                                                      : elapsed;

    juce::MessageManager::callAsync([this, alive = std::weak_ptr<bool> (liveness), beatsElapsed, gridElapsed]
        {
            if (alive.expired()) return;
            if (onElapsedUpdate)
                onElapsedUpdate(beatsElapsed);
            trackPlayerSubjects.notifyMidPlay(gridElapsed);
        });

    for (auto& track : tracks)
    {
        auto& sequence = filteredSequences[track.filteredSequenceIndex];
        while (track.nextEventIndex < sequence.getNumEvents())
        {
            const auto& midiEvent = sequence.getEventPointer(track.nextEventIndex)->message;
            double eventTime = midiEvent.getTimeStamp();

            if (eventTime <= elapsed)
            {
                if (hasMidiOut)
                    midiOut->sendMessageNow(midiEvent);
                if (hasInjectCallback)
                    onMidiMessage(midiEvent);
                track.nextEventIndex++;
            }
            else break;
        }
    }

    bool allDone = std::all_of(tracks.begin(), tracks.end(),
        [this](const TrackPlaybackData& trackData) {
            return trackData.nextEventIndex >= filteredSequences[trackData.filteredSequenceIndex].getNumEvents();
        });

    if (allDone)
        stop();
}

const std::vector<TrackEntry>& MultipleTrackPlayer::getCurrentTracks() const
{
    return currentTracks;
}
