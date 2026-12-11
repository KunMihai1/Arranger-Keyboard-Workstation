#pragma once

#include <JuceHeader.h>
#include <array>
#include "Common/VoicePart.h"

/** A style's tempo mode as saved: automatic until it settles (spec 2026-12-11-voice-track, decision 1). */
enum class StyleTempoMode
{
    automatic,   ///< Song when the style's song has a voice, otherwise Fixed (as before); not saved
    fixed,
    song
};

/** One voice part's settings in a style. */
struct VoicePartSettings
{
    static constexpr double silentVolume = 0.0;
    static constexpr double fullVolume   = 127.0;   // the track faders' scale

    juce::String file;                 ///< the chosen file; empty = the part's file beside the song
    double       volume = fullVolume;
    bool         muted  = false;
};

/** The voice track's per-style settings, saved in allStyles.json with the style. Pure. */
struct StyleVoiceSettings
{
    StyleTempoMode tempoMode = StyleTempoMode::automatic;
    std::array<VoicePartSettings, VoiceParts::count> parts;

    VoicePartSettings&       part (VoicePart voicePart)       { return parts[static_cast<size_t> (VoiceParts::indexOf (voicePart))]; }
    const VoicePartSettings& part (VoicePart voicePart) const { return parts[static_cast<size_t> (VoiceParts::indexOf (voicePart))]; }

    /** Adds this style's voice keys (the tempo mode only once it is not automatic). */
    void writeTo (juce::DynamicObject& styleObject) const;
    /** A style saved before the voice track has none of the keys: the defaults. */
    static StyleVoiceSettings readFrom (const juce::DynamicObject& styleObject);
};
