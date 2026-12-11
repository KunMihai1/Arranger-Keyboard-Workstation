#pragma once

#include <JuceHeader.h>
#include "Common/VoicePart.h"

/** Where a voice part's audio comes from (spec 2026-12-11-voice-track, 3.4). */
struct VoiceLocation
{
    enum class Source
    {
        none,      ///< nothing chosen and no yt2midi file beside the song
        found,     ///< the part's yt2midi file beside the song's MIDI
        chosen,    ///< the file the owner chose for this style
        missing    ///< the chosen file is gone (shown red; the MIDI still plays)
    };

    Source     source = Source::none;
    juce::File file;   ///< for missing: the file that was chosen

    /** A file to load: found or chosen. */
    bool hasFile() const { return source == Source::found || source == Source::chosen; }
};

namespace VoiceFileLocator
{
    /** A chosen file wins (missing if it is gone); otherwise the part's file beside the song's MIDI; otherwise none.
        storedPath: the style's chosen file, empty for automatic. songMidi: the style's first filled strip's file. */
    VoiceLocation locate (VoicePart part, const juce::String& storedPath, const juce::File& songMidi);
}
