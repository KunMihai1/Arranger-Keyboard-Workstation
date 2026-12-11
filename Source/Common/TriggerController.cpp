#include "TriggerController.h"

TriggerController::TriggerController() = default;

TriggerBindings& TriggerController::bindings()             { return triggerBindings; }
const TriggerBindings& TriggerController::bindings() const { return triggerBindings; }

void TriggerController::bindingsChanged()
{
    if (applyNoteTable)
        applyNoteTable (triggerBindings.noteTable());
}

bool TriggerController::mayFire() const
{
    return canFire && canFire();
}

bool TriggerController::keyPressed (const juce::KeyPress& key)
{
    if (! mayFire() || (textFieldHasFocus && textFieldHasFocus()))
        return false;

    if (const auto action = router.keyDown (key, false); action.has_value())
    {
        if (fire)
            fire (*action);
        return true;
    }
    return router.isBound (key);   // its press repeating: nothing more to do, and it must not shift the octave
}

void TriggerController::keysChanged (const std::function<bool (int keyCode)>& isKeyDown)
{
    router.keysChanged (isKeyDown);
}

void TriggerController::forgetHeldKeys()
{
    router.forgetHeldKeys();
}

bool TriggerController::isTriggerKey (const juce::KeyPress& key) const
{
    return mayFire() && router.isBound (key);
}

void TriggerController::pianoTrigger (int actionIndex)
{
    constexpr int firstAction = static_cast<int> (TriggerAction::intro1);
    constexpr int lastAction  = static_cast<int> (TriggerActions::lastAction);
    if (! mayFire() || actionIndex < firstAction || actionIndex > lastAction)
        return;
    if (fire)
        fire (static_cast<TriggerAction> (actionIndex));
}

void TriggerController::loadPc (const juce::PropertySet& store)
{
    triggerBindings.loadPc (store);
}

void TriggerController::openKeyboard (const juce::PropertySet& store, const juce::String& keyboardKey)
{
    openKeyboardKey = keyboardKey;
    if (keyboardKey.isEmpty())
        triggerBindings.clearPiano();   // the PC keyboard plays: no piano note is a trigger
    else
        triggerBindings.loadPiano (store, keyboardKey);
    bindingsChanged();
}

juce::String TriggerController::keyboard() const { return openKeyboardKey; }

void TriggerController::save (juce::PropertySet& store) const
{
    triggerBindings.savePc (store);
    if (openKeyboardKey.isNotEmpty())
        triggerBindings.savePiano (store, openKeyboardKey);
}
