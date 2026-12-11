// CurrentStyleComponent: the voice track and song timing (spec 2026-12-11-voice-track). The decisions live in StyleVoice
// and SongTimeline (unit-tested); this file connects them to the strips, the tempo and the track player.
#include "CurrentStyleComponent.h"

namespace
{
    namespace VoiceText
    {
        const juce::String cantRead    = ": can't read ";
        const juce::String fileMissing = ": file missing, ";
    }
}

void CurrentStyleComponent::voiceInit()
{
    styleVoice.onFilesChanged = [this] { if (onVoiceFilesChanged) onVoiceFilesChanged(); };
    styleVoice.onGainChanged  = [this] (VoicePart part, float gain) { if (onVoiceGainChanged) onVoiceGainChanged (part, gain); };
}

juce::File CurrentStyleComponent::voiceFileToLoad (VoicePart part) const { return styleVoice.fileToLoad (part); }
float CurrentStyleComponent::voiceGain (VoicePart part) const            { return styleVoice.gain (part); }
TempoMode CurrentStyleComponent::getTempoMode() const                     { return styleVoice.tempoMode(); }

void CurrentStyleComponent::voiceLoadFinished (VoicePart part, const juce::File& file, bool loaded)
{
    styleVoice.loadFinished (part, file, loaded);
    if (! loaded && file == styleVoice.fileToLoad (part) && onInfo)
        onInfo (VoiceParts::label (part) + VoiceText::cantRead + file.getFileName());
}

bool CurrentStyleComponent::toggleVoiceMute (VoicePart part)
{
    const bool muted = styleVoice.toggleMuted (part);
    if (anyTrackChanged)
        anyTrackChanged();   // remembered with the style
    return muted;
}

void CurrentStyleComponent::setSongClock (std::shared_ptr<SongClockShare> share)
{
    if (trackPlayer)
        trackPlayer->setSongClock (std::move (share));
}

juce::File CurrentStyleComponent::firstFilledSongFile() const
{
    for (const auto* strip : allTracks)
    {
        const auto found = mapUuidToTrackEntry.find (strip->getUsedID());
        if (found != mapUuidToTrackEntry.end() && found->second != nullptr)
            return found->second->file;
    }
    return {};
}

void CurrentStyleComponent::openVoice (const StyleVoiceSettings& settings)
{
    styleVoice.open (settings, firstFilledSongFile());
    referenceTempoPending = false;
    reportMissingVoices();
    // An automatic style whose song has a voice settles into Song; its saved tempo gives way to the song's own.
    // Still opening: the host rebuilds the tracks after loadJson.
    if (styleVoice.settleAutomaticMode() && styleVoice.getSong() != juce::File())
        setTempo (referenceTempo());
}

void CurrentStyleComponent::refreshVoiceSong()
{
    if (styleVoice.setSong (firstFilledSongFile()))
    {
        reportMissingVoices();
        referenceTempoPending = styleVoice.getSong() != juce::File();   // no song: the tempo stays as it is
    }
    if (styleVoice.settleAutomaticMode() && styleVoice.getSong() != juce::File())
        referenceTempoPending = true;

    if (styleVoice.tempoMode() != TempoMode::song)
        referenceTempoPending = false;
    if (! referenceTempoPending || (trackPlayer != nullptr && trackPlayer->isPlaying()))
        return;   // playing: the song that plays keeps its speed; the next Start takes the new song's tempo

    referenceTempoPending = false;
    commitTempo (referenceTempo());
}

double CurrentStyleComponent::referenceTempo() const
{
    // At the song's average tempo a Song-mode song plays at its own speed, its voice untouched.
    return juce::jlimit (tempoSlider.getMinimum(), tempoSlider.getMaximum(), styleVoice.timeline().referenceTempo());
}

void CurrentStyleComponent::reportMissingVoices()
{
    for (const auto part : VoiceParts::all)
        if (styleVoice.state (part) == StyleVoice::PartState::missing && onInfo)
            onInfo (VoiceParts::label (part) + VoiceText::fileMissing + styleVoice.location (part).file.getFileName());
}

void CurrentStyleComponent::prepareSongTiming (std::vector<TrackEntry>& tracksToPlay)
{
    const auto timeline = styleVoice.timeline();
    for (auto& track : tracksToPlay)
        timeline.moveToSongTimeline (track.sequence, currentTempo);
    trackPlayer->setSongTimeline (timeline);
}
