#include "VoiceFileLocator.h"

namespace VoiceFileLocator
{
    VoiceLocation locate (VoicePart part, const juce::String& storedPath, const juce::File& songMidi)
    {
        if (storedPath.isNotEmpty())
        {
            if (! juce::File::isAbsolutePath (storedPath))
                return { VoiceLocation::Source::missing, {} };   // juce::File asserts on a relative path
            const juce::File chosen (storedPath);
            return { chosen.existsAsFile() ? VoiceLocation::Source::chosen : VoiceLocation::Source::missing, chosen };
        }

        if (songMidi == juce::File())
            return {};

        const auto beside = songMidi.getSiblingFile (VoiceParts::fileName (part));
        if (beside.existsAsFile())
            return { VoiceLocation::Source::found, beside };
        return {};
    }
}
