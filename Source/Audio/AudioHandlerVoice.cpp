// AudioHandler: loading the voice track's parts (spec 2026-12-11-voice-track, 4.3). The playing is VoiceTrack's.
#include "AudioHandler.h"

void AudioHandler::loadVoice (VoicePart part, const juce::File& file)
{
    const auto index = static_cast<size_t> (VoiceParts::indexOf (part));
    if (file == requestedVoiceFiles[index] && currentSampleRate == requestedVoiceRates[index])
    {
        // Already here (or on its way: its own report follows). Report a finished one again: the style may have gone
        // to another file and back meanwhile (external MIDI loads nothing) and now waits for this file's result.
        if (voiceLoadResults[index] != VoiceLoadResult::pending && file != juce::File() && onVoiceLoaded)
            onVoiceLoaded (part, file, voiceLoadResults[index] == VoiceLoadResult::loaded);
        return;
    }
    requestedVoiceFiles[index] = file;
    requestedVoiceRates[index] = currentSampleRate;
    const int request = ++voiceRequests[index];
    voiceLoadResults[index] = VoiceLoadResult::pending;

    if (file == juce::File())
    {
        voiceTracks[index].setAudio (std::make_unique<VoiceAudio>());
        return;
    }

    sfzLoaders.addJob ([this, part, index, file, request, rate = currentSampleRate, alive = std::weak_ptr<bool> (aliveToken)]
    {
        juce::String error;
        // Shared: the posted message is copied. It holds the decoded file until the message thread takes it.
        auto audio = std::make_shared<std::unique_ptr<VoiceAudio>> (VoiceAudio::decode (file, formatManager, rate, error));
        juce::MessageManager::callAsync ([this, part, index, file, request, audio, alive]
        {
            if (alive.expired() || request != voiceRequests[index])
                return;   // the handler is gone, or a newer file was asked for meanwhile
            const bool loaded = *audio != nullptr;
            voiceLoadResults[index] = loaded ? VoiceLoadResult::loaded : VoiceLoadResult::unreadable;
            voiceTracks[index].setAudio (loaded ? std::move (*audio) : std::make_unique<VoiceAudio>());
            if (onVoiceLoaded)
                onVoiceLoaded (part, file, loaded);
        });
    });
}

void AudioHandler::setVoiceGain (VoicePart part, float gain)
{
    voiceTracks[static_cast<size_t> (VoiceParts::indexOf (part))].setGain (gain);
}

void AudioHandler::releaseRetiredVoices()
{
    for (auto& voice : voiceTracks)
        voice.releaseRetired();
}

void AudioHandler::reloadVoicesForRate()
{
    juce::MessageManager::callAsync ([this, alive = std::weak_ptr<bool> (aliveToken)]
    {
        if (alive.expired())
            return;
        for (const auto part : VoiceParts::all)
        {
            const auto index = static_cast<size_t> (VoiceParts::indexOf (part));
            if (requestedVoiceFiles[index] != juce::File() && requestedVoiceRates[index] != currentSampleRate)
                loadVoice (part, requestedVoiceFiles[index]);
        }
    });
}
