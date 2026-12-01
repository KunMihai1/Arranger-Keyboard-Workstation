// MainComponent: assignable triggers (spec 2026-12-01-assignable-triggers). The decisions live in TriggerController
// (unit-tested); this file only connects it to the panel, the keys, the MIDI gate and the settings file.
#include "MainComponent.h"

void MainComponent::triggersInit()
{
    // Keys and notes fire only on the play scene (the panel is showing) and never under an alert.
    triggers.canFire = [this] { return stagePanel != nullptr && stagePanel->isShowing() && StageAlert::current() == nullptr; };
    triggers.textFieldHasFocus = [] { return dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr; };
    triggers.fire = [this] (TriggerAction action) { if (stagePanel != nullptr) stagePanel->trigger (action); };
    triggers.applyNoteTable = [this] (const TriggerBindings::NoteTable& table) { midiHandler.setTriggerNotes (table); };

    if (propertiesFile != nullptr)
        triggers.loadPc (*propertiesFile);

    keyListener.isTriggerKey = [this] (const juce::KeyPress& key) { return triggers.isTriggerKey (key); };

    // The MIDI gate calls this on the MIDI input thread: the action runs on the message thread.
    midiHandler.onTriggerNote = [safeThis = juce::Component::SafePointer<MainComponent> (this)] (int actionIndex)
    {
        juce::MessageManager::callAsync ([safeThis, actionIndex]
        {
            if (safeThis != nullptr)
                safeThis->triggers.pianoTrigger (actionIndex);
        });
    };
}

void MainComponent::openTriggerKeyboard (const juce::String& vendorId, const juce::String& productId)
{
    if (propertiesFile == nullptr)
        return;
    const bool pcKeyboardPlays = keyListener.getIsKeyboardInput();
    triggers.openKeyboard (*propertiesFile, pcKeyboardPlays ? juce::String() : TriggerBindings::deviceKey (vendorId, productId));
}

void MainComponent::saveTriggers()
{
    if (propertiesFile == nullptr)
        return;
    triggers.save (*propertiesFile);
    propertiesFile->saveIfNeeded();
}

bool MainComponent::keyStateChanged (bool, juce::Component*)
{
    triggers.keysChanged ([] (int keyCode) { return juce::KeyPress::isKeyCurrentlyDown (keyCode); });
    return false;
}
