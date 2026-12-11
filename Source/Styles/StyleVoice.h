#pragma once

#include <JuceHeader.h>
#include "StyleVoiceSettings.h"
#include "Audio/VoiceFileLocator.h"
#include "Playback/SongTimeline.h"

/**
    The open style's voice track and song timing (spec 2026-12-11-voice-track): its settings, its song (the first
    filled strip's MIDI file) with that file's tempo map, where each voice part comes from, how loud it plays and the
    tempo mode in effect. Message thread; the host connects the callbacks to the audio engine. No UI.
*/
class StyleVoice
{
public:
    /** What a part's strip will show (the caption states of spec 4.5). */
    enum class PartState { none, loading, ready, missing, unreadable };

    /** The files to load changed (fileToLoad): the host hands them to the audio engine. */
    std::function<void()> onFilesChanged;
    /** A part's level changed (fader x MUTE, 0..1): the host hands it to the audio engine. */
    std::function<void (VoicePart part, float gain)> onGainChanged;

    /** A style was opened: its saved settings, and no song until setSong. */
    void setSettings (const StyleVoiceSettings& newSettings);
    const StyleVoiceSettings& getSettings() const { return settings; }
    /** A style was opened with its song: settings and song together, located once (no load for the old song). */
    void open (const StyleVoiceSettings& newSettings, const juce::File& songMidi);

    /** The style's song; reads its tempo map when the file changed. Returns true when it changed. */
    bool setSong (const juce::File& songMidi);
    juce::File getSong() const { return song; }

    VoiceLocation location (VoicePart part) const;
    /** The file the audio engine should hold for the part: found or chosen, else none. */
    juce::File fileToLoad (VoicePart part) const;
    PartState state (VoicePart part) const;
    /** The audio engine finished (or failed) loading a part's file. */
    void loadFinished (VoicePart part, const juce::File& file, bool loaded);
    /** A part has a file to play. */
    bool hasVoice() const;

    float gain (VoicePart part) const;
    void setVolume (VoicePart part, double volume);
    void setMuted (VoicePart part, bool muted);
    /** MUTE pressed (button or trigger): returns the new state. */
    bool toggleMuted (VoicePart part);
    /** Choose... a file for the part; an empty path goes back to the file beside the song. */
    void chooseFile (VoicePart part, const juce::String& path);

    /** The mode in effect: an automatic style plays Song when it has a voice, Fixed (as before) otherwise. */
    TempoMode tempoMode() const;
    void setTempoMode (TempoMode mode);
    /** An automatic style whose song has a voice becomes an explicit Song style (saved with it from then on).
        Returns true when it did: the caller sets the tempo to the song's reference tempo. */
    bool settleAutomaticMode();
    /** The timeline the track player plays this style's song on. */
    SongTimeline timeline() const;

private:
    static size_t indexOf (VoicePart part) { return static_cast<size_t> (VoiceParts::indexOf (part)); }
    /** Locates both parts again; a part whose file changed starts loading and the host is told. */
    void relocate();
    void reportGain (VoicePart part) const;

    StyleVoiceSettings settings;
    juce::File song;
    SongTempoMap songTempoMap;
    std::array<VoiceLocation, VoiceParts::count> locations;
    std::array<PartState, VoiceParts::count> states { PartState::none, PartState::none };
};
