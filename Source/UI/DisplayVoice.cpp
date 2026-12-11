// Display: the open style's voice track, passed through to its CurrentStyleComponent (spec 2026-12-11-voice-track).
#include "Display.h"

juce::File Display::voiceFileToLoad (VoicePart part) const
{
    return currentStyleComponent ? currentStyleComponent->voiceFileToLoad (part) : juce::File();
}

float Display::voiceGain (VoicePart part) const
{
    constexpr float silent = 0.0f;
    return currentStyleComponent ? currentStyleComponent->voiceGain (part) : silent;
}

void Display::voiceLoadFinished (VoicePart part, const juce::File& file, bool loaded)
{
    if (currentStyleComponent)
        currentStyleComponent->voiceLoadFinished (part, file, loaded);
}

bool Display::toggleVoiceMute (VoicePart part)
{
    return currentStyleComponent ? currentStyleComponent->toggleVoiceMute (part) : false;
}

void Display::setSongClock (std::shared_ptr<SongClockShare> share)
{
    pendingSongClock = share;
    if (currentStyleComponent)
        currentStyleComponent->setSongClock (std::move (share));
}
