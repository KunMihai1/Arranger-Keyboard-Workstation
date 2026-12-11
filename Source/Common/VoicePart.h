#pragma once

#include <JuceHeader.h>
#include <array>

/*  The voice track's two parts (spec 2026-12-11-voice-track, decision 3): the lead singer and the backing singers,
    each its own audio file beside the song's MIDI, with its own fader and MUTE. */
enum class VoicePart { lead, backing };

namespace VoiceParts
{
    constexpr int count = 2;
    constexpr std::array<VoicePart, count> all { VoicePart::lead, VoicePart::backing };

    constexpr int indexOf (VoicePart part) { return static_cast<int> (part); }

    /** The file yt2midi writes for the part next to song.mid. */
    inline juce::String fileName (VoicePart part)
    {
        static const juce::String leadFile    = "vocals_lead.wav";
        static const juce::String backingFile = "vocals_backing.wav";
        return part == VoicePart::lead ? leadFile : backingFile;
    }

    /** The part's name on the panel screen and the Controls page. */
    inline juce::String label (VoicePart part)
    {
        static const juce::String leadLabel    = "Lead voice";
        static const juce::String backingLabel = "Backing voices";
        return part == VoicePart::lead ? leadLabel : backingLabel;
    }
}
