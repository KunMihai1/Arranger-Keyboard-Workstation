#pragma once

#include "TriggerKeyRouter.h"
#include <functional>

/** The app's trigger bindings and when they fire (spec 2026-12-01-assignable-triggers): a PC key or a piano note
    fires its action only while the play scene can take it (canFire), a key never while a text field has the focus,
    once per press. Hands the open keyboard's piano notes to the MIDI gate (applyNoteTable) and saves both. No UI,
    no device: the host connects the callbacks. Message thread only. */
class TriggerController
{
public:
    TriggerController();

    std::function<void (TriggerAction action)> fire;
    std::function<bool()> canFire;
    std::function<bool()> textFieldHasFocus;
    std::function<void (const TriggerBindings::NoteTable& table)> applyNoteTable;

    TriggerBindings& bindings();
    const TriggerBindings& bindings() const;

    /** After the bindings changed (the Controls page): hands the new note table to the MIDI gate. */
    void bindingsChanged();

    /** JUCE's keyPressed: true when the key was a trigger (fired, or its press repeating) and must go no further. */
    bool keyPressed (const juce::KeyPress& key);
    /** JUCE's keyStateChanged. */
    void keysChanged (const std::function<bool (int keyCode)>& isKeyDown);
    /** The app lost the keyboard focus: a key let go meanwhile must fire on its next press. */
    void forgetHeldKeys();
    /** For KeyboardListener: a bound key that may fire plays no note. */
    bool isTriggerKey (const juce::KeyPress& key) const;

    /** A bound piano note was played (the MIDI gate's action index, posted to the message thread). */
    void pianoTrigger (int actionIndex);

    void loadPc (const juce::PropertySet& store);
    /** The MIDI keyboard now open (TriggerBindings::deviceKey); empty for none (PC keyboard input). */
    void openKeyboard (const juce::PropertySet& store, const juce::String& keyboardKey);
    juce::String keyboard() const;
    void save (juce::PropertySet& store) const;

private:
    bool mayFire() const;

    TriggerBindings triggerBindings;
    TriggerKeyRouter router { triggerBindings };
    juce::String openKeyboardKey;
};
