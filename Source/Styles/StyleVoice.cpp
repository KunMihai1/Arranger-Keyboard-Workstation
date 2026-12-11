#include "StyleVoice.h"

#include <algorithm>

namespace
{
    constexpr float silent = 0.0f;

    SongTempoMap readTempoMap (const juce::File& songMidi)
    {
        juce::FileInputStream stream (songMidi);
        juce::MidiFile file;
        if (! stream.openedOk() || ! file.readFrom (stream))
            return {};
        return SongTempoMap::fromMidiFile (file);
    }
}

void StyleVoice::setSettings (const StyleVoiceSettings& newSettings)
{
    settings = newSettings;
    relocate();
    for (const auto part : VoiceParts::all)
        reportGain (part);
}

void StyleVoice::open (const StyleVoiceSettings& newSettings, const juce::File& songMidi)
{
    settings = newSettings;
    if (songMidi != song)
    {
        song = songMidi;
        songTempoMap = song == juce::File() ? SongTempoMap() : readTempoMap (song);
    }
    relocate();
    for (const auto part : VoiceParts::all)
        reportGain (part);
}

bool StyleVoice::setSong (const juce::File& songMidi)
{
    if (songMidi == song)
        return false;
    song = songMidi;
    songTempoMap = song == juce::File() ? SongTempoMap() : readTempoMap (song);
    relocate();
    return true;
}

VoiceLocation StyleVoice::location (VoicePart part) const { return locations[indexOf (part)]; }

juce::File StyleVoice::fileToLoad (VoicePart part) const
{
    const auto& partLocation = locations[indexOf (part)];
    return partLocation.hasFile() ? partLocation.file : juce::File();
}

StyleVoice::PartState StyleVoice::state (VoicePart part) const { return states[indexOf (part)]; }

void StyleVoice::loadFinished (VoicePart part, const juce::File& file, bool loaded)
{
    if (file != fileToLoad (part) || file == juce::File())
        return;   // an older request
    states[indexOf (part)] = loaded ? PartState::ready : PartState::unreadable;
}

bool StyleVoice::hasVoice() const
{
    return std::any_of (locations.begin(), locations.end(), [] (const VoiceLocation& partLocation) { return partLocation.hasFile(); });
}

float StyleVoice::gain (VoicePart part) const
{
    const auto& partSettings = settings.part (part);
    if (partSettings.muted)
        return silent;
    return static_cast<float> (partSettings.volume / VoicePartSettings::fullVolume);
}

void StyleVoice::setVolume (VoicePart part, double volume)
{
    settings.part (part).volume = juce::jlimit (VoicePartSettings::silentVolume, VoicePartSettings::fullVolume, volume);
    reportGain (part);
}

void StyleVoice::setMuted (VoicePart part, bool muted)
{
    settings.part (part).muted = muted;
    reportGain (part);
}

bool StyleVoice::toggleMuted (VoicePart part)
{
    setMuted (part, ! settings.part (part).muted);
    return settings.part (part).muted;
}

void StyleVoice::chooseFile (VoicePart part, const juce::String& path)
{
    settings.part (part).file = path;
    relocate();
}

TempoMode StyleVoice::tempoMode() const
{
    switch (settings.tempoMode)
    {
        case StyleTempoMode::fixed: return TempoMode::fixed;
        case StyleTempoMode::song:  return TempoMode::song;
        case StyleTempoMode::automatic: break;
    }
    return hasVoice() ? TempoMode::song : TempoMode::fixed;
}

void StyleVoice::setTempoMode (TempoMode mode)
{
    settings.tempoMode = mode == TempoMode::song ? StyleTempoMode::song : StyleTempoMode::fixed;
}

bool StyleVoice::settleAutomaticMode()
{
    if (settings.tempoMode != StyleTempoMode::automatic || ! hasVoice())
        return false;
    settings.tempoMode = StyleTempoMode::song;
    return true;
}

SongTimeline StyleVoice::timeline() const
{
    return SongTimeline (tempoMode(), songTempoMap);
}

void StyleVoice::relocate()
{
    bool filesChanged = false;
    for (const auto part : VoiceParts::all)
    {
        const auto previousFile = fileToLoad (part);
        auto& partLocation = locations[indexOf (part)];
        partLocation = VoiceFileLocator::locate (part, settings.part (part).file, song);

        if (partLocation.hasFile())
        {
            if (partLocation.file != previousFile)
                states[indexOf (part)] = PartState::loading;
        }
        else
        {
            states[indexOf (part)] = partLocation.source == VoiceLocation::Source::missing ? PartState::missing : PartState::none;
        }
        filesChanged = filesChanged || fileToLoad (part) != previousFile;
    }
    if (filesChanged && onFilesChanged)
        onFilesChanged();
}

void StyleVoice::reportGain (VoicePart part) const
{
    if (onGainChanged)
        onGainChanged (part, gain (part));
}
