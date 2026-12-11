#include "StyleVoiceSettings.h"
#include "Common/PersistedKeys.h"

namespace
{
    struct PartKeys
    {
        const juce::String& file;
        const juce::String& volume;
        const juce::String& muted;
    };

    PartKeys keysFor (VoicePart part)
    {
        if (part == VoicePart::lead)
            return { AllStylesJsonKeys::voiceLeadFile, AllStylesJsonKeys::voiceLeadVolume, AllStylesJsonKeys::voiceLeadMuted };
        return { AllStylesJsonKeys::voiceBackingFile, AllStylesJsonKeys::voiceBackingVolume, AllStylesJsonKeys::voiceBackingMuted };
    }
}

void StyleVoiceSettings::writeTo (juce::DynamicObject& styleObject) const
{
    if (tempoMode != StyleTempoMode::automatic)
        styleObject.setProperty (AllStylesJsonKeys::tempoMode, tempoMode == StyleTempoMode::song ? AllStylesJsonKeys::tempoModeSong
                                                                                                 : AllStylesJsonKeys::tempoModeFixed);
    for (const auto voicePart : VoiceParts::all)
    {
        const auto keys = keysFor (voicePart);
        const auto& settings = part (voicePart);
        styleObject.setProperty (keys.file, settings.file);
        styleObject.setProperty (keys.volume, settings.volume);
        styleObject.setProperty (keys.muted, settings.muted);
    }
}

StyleVoiceSettings StyleVoiceSettings::readFrom (const juce::DynamicObject& styleObject)
{
    StyleVoiceSettings settings;
    const auto mode = styleObject.getProperty (AllStylesJsonKeys::tempoMode).toString();
    if (mode == AllStylesJsonKeys::tempoModeSong)
        settings.tempoMode = StyleTempoMode::song;
    else if (mode == AllStylesJsonKeys::tempoModeFixed)
        settings.tempoMode = StyleTempoMode::fixed;

    for (const auto voicePart : VoiceParts::all)
    {
        const auto keys = keysFor (voicePart);
        auto& partSettings = settings.part (voicePart);
        partSettings.file = styleObject.getProperty (keys.file).toString();
        if (styleObject.hasProperty (keys.volume))
            partSettings.volume = juce::jlimit (VoicePartSettings::silentVolume, VoicePartSettings::fullVolume,
                                                static_cast<double> (styleObject.getProperty (keys.volume)));
        if (styleObject.hasProperty (keys.muted))
            partSettings.muted = static_cast<bool> (styleObject.getProperty (keys.muted));
    }
    return settings;
}
