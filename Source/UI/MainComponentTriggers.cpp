// MainComponent: assignable triggers (spec 2026-12-01-assignable-triggers). The decisions live in TriggerController and
// ControlsView (unit-tested); this file only connects them to the panel, the keys, the MIDI gate, the Settings page and
// the settings file.
#include "MainComponent.h"

namespace
{
    namespace TriggerText
    {
        const juce::String general       = "General";
        const juce::String controls      = "Controls";
        const juce::String pianoKeysOf   = "Piano keys of";
        const juce::String resetTitle    = "Reset keys";
        const juce::String resetQuestion = "Put every PC key back to the defaults and remove this keyboard's piano keys?";
        const juce::String resetConfirm  = "Reset";
        const juce::String unnamedKeyboard = "MIDI keyboard";   // a keyboard the device list has no name for
    }
}

void MainComponent::triggersInit()
{
    // Keys and notes fire only on the play scene (the panel is showing) and never under an alert.
    triggers.canFire = [this]
    {
        return stagePanel != nullptr && stagePanel->isShowing() && stagePanel->isEnabled()   // asleep on Log in / Home
            && StageAlert::current() == nullptr;
    };
    triggers.textFieldHasFocus = [] { return dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr; };
    triggers.fire = [this] (TriggerAction action)
    {
        if (const auto part = TriggerActions::voicePartToMute (action); part.has_value())
            toggleVoiceMute (*part);   // no panel button: the voice track's MUTE
        else if (stagePanel != nullptr)
            stagePanel->trigger (action);
    };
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

    controlsInit();
}

void MainComponent::controlsInit()
{
    if (settingsPage == nullptr)
        return;

    controlsView = std::make_unique<ControlsView> (triggers.bindings());
    controlsView->onBindingsChanged = [this] { triggers.bindingsChanged(); saveTriggers(); };
    controlsView->onMessage = [this] (const juce::String& text) { showStageMessage (text); };
    controlsView->isNoteKey = [this] (const juce::KeyPress& key) { return keyListener.mapKeyMidi (key) >= MidiFacts::lowestNote; };
    controlsView->beginNoteLearn = [this] (std::function<void (int note)> onNote)
    {
        // The note arrives on the MIDI input thread; the view takes it on the message thread.
        midiHandler.beginNoteLearn ([onNote] (int note) { juce::MessageManager::callAsync ([onNote, note] { onNote (note); }); });
    };
    controlsView->cancelNoteLearn = [this] { midiHandler.cancelNoteLearn(); };
    controlsView->confirmReset = [] (std::function<void()> reset)
    {
        StageAlert::showQuestion (TriggerText::resetTitle, TriggerText::resetQuestion, TriggerText::resetConfirm, std::move (reset));
    };
    controlsView->setKeyboard (triggerKeyboardName);
    settingsPage->addChildComponent (*controlsView);   // last: it covers the General columns when shown

    settingsGeneralButton  = std::make_unique<SegButton> (TriggerText::general, SegButton::Style::seg, true);
    settingsControlsButton = std::make_unique<SegButton> (TriggerText::controls, SegButton::Style::seg, true);
    settingsGeneralButton->onClick  = [this] { showSettingsControls (false); };
    settingsControlsButton->onClick = [this] { showSettingsControls (true); };
    settingsPage->setLeadingActions ({ settingsGeneralButton.get(), settingsControlsButton.get() });

    pianoKeysOfLabel = std::make_unique<SilkLabel> (TriggerText::pianoKeysOf, SilkLabel::Tone::dim);
    keyboardReadout  = std::make_unique<LcdReadout>();

    auto generalLayout = settingsPage->onLayoutContent;
    settingsPage->onLayoutContent = [this, generalLayout] (juce::Rectangle<int> area, float scale)
    {
        if (generalLayout != nullptr)
            generalLayout (area, scale);
        pianoKeysOfLabel->setScale (scale);
        controlsView->setScale (scale);
        controlsView->setBounds (area);
    };

    showSettingsControls (false);
}

void MainComponent::showSettingsControls (bool controls)
{
    if (controlsView == nullptr)
        return;

    settingsGeneralButton->setLedOn (! controls);
    settingsControlsButton->setLedOn (controls);
    controlsView->setKeyboard (triggerKeyboardName);
    keyboardReadout->setText (controlsView->keyboardLabel());
    controlsView->setVisible (controls);
    midiWindow->setVisible (! controls);   // its fields reach a pixel past the content area the view covers
    if (controls)
        controlsView->toFront (false);
    settingsPage->setActions (controls ? std::vector<juce::Component*> { pianoKeysOfLabel.get(), keyboardReadout.get() }
                                       : std::vector<juce::Component*> {});
}

void MainComponent::openTriggerKeyboard (const juce::String& vendorId, const juce::String& productId, const juce::String& keyboardName)
{
    if (propertiesFile == nullptr)
        return;
    const bool pcKeyboardPlays = keyListener.getIsKeyboardInput();
    triggerKeyboardName = pcKeyboardPlays ? juce::String() : (keyboardName.isNotEmpty() ? keyboardName : TriggerText::unnamedKeyboard);
    triggers.openKeyboard (*propertiesFile, pcKeyboardPlays ? juce::String() : TriggerBindings::deviceKey (vendorId, productId));
    if (controlsView != nullptr)
        showSettingsControls (controlsView->isVisible());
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
