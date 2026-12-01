#include <JuceHeader.h>
#include "Common/TriggerController.h"

/*  TriggerController holds the app's trigger bindings and decides when a key or a piano note fires
    (spec 2026-12-01-assignable-triggers-design): only while the play scene can take it, never while a text field has
    the keyboard focus, once per press. It hands the open keyboard's piano notes to the MIDI gate and saves both. */

namespace TriggerControllerTestValues
{
    const juce::String testName     = "Trigger controller";
    const juce::String testCategory = "Unit";

    const juce::String boundKeyFires        = "a bound key fires its action once and is consumed while held";
    const juce::String nothingOffStage      = "off the play scene keys and notes fire nothing and keys pass on";
    const juce::String typingPassesKeys     = "while a text field has the focus a bound key passes on unfired";
    const juce::String unboundKeyPasses     = "an unbound key passes on";
    const juce::String pianoNoteFires       = "a piano trigger fires its action on the play scene";
    const juce::String keyboardNotesApplied = "opening a keyboard loads its piano notes and hands them to the MIDI gate";
    const juce::String noKeyboardNoNotes    = "with no MIDI keyboard (PC keyboard) no note is a trigger";
    const juce::String savesBoth            = "saving writes the PC keys and the open keyboard's notes";
    const juce::String noteKeyReportedBound = "a bound key is reported to the note listener only while it may fire";

    const juce::KeyPress functionOne { juce::KeyPress::F1Key };
    const juce::KeyPress letterR     { 'R' };
    const juce::KeyPress letterQ     { 'Q' };

    const juce::String keyboardVid = "0499";
    const juce::String keyboardPid = "1622";
    const juce::String noKeyboard  = {};
    constexpr int lowestC  = 24;
    constexpr int noAction = TriggerBindings::noAction;
}

using namespace TriggerControllerTestValues;

class TriggerControllerTest : public juce::UnitTest
{
    struct Rig
    {
        TriggerController controller;
        std::vector<TriggerAction> fired;
        bool onStage = true;
        bool typing = false;
        TriggerBindings::NoteTable applied {};
        int tablesApplied {};

        Rig()
        {
            applied.fill (noAction);
            controller.fire              = [this] (TriggerAction action) { fired.push_back (action); };
            controller.canFire           = [this] { return onStage; };
            controller.textFieldHasFocus = [this] { return typing; };
            controller.applyNoteTable    = [this] (const TriggerBindings::NoteTable& table) { applied = table; ++tablesApplied; };
        }
    };

public:
    TriggerControllerTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        beginTest (boundKeyFires);
        {
            Rig rig;
            expect (rig.controller.keyPressed (functionOne));
            expect (rig.controller.keyPressed (functionOne));      // auto-repeat: still consumed ...
            expect (rig.fired == std::vector<TriggerAction> { TriggerAction::var1 });   // ... but fired once
            rig.controller.keysChanged ([] (int) { return false; });
            expect (rig.controller.keyPressed (functionOne));
            expect (rig.fired == std::vector<TriggerAction> { TriggerAction::var1, TriggerAction::var1 });
        }

        beginTest (nothingOffStage);
        {
            Rig rig;
            rig.onStage = false;
            expect (! rig.controller.keyPressed (functionOne));
            rig.controller.pianoTrigger (static_cast<int> (TriggerAction::start));
            expect (rig.fired.empty());
        }

        beginTest (typingPassesKeys);
        {
            Rig rig;
            rig.typing = true;
            expect (! rig.controller.keyPressed (functionOne));
            expect (rig.fired.empty());
        }

        beginTest (unboundKeyPasses);
        {
            Rig rig;
            expect (! rig.controller.keyPressed (letterR));
            expect (rig.fired.empty());
        }

        beginTest (pianoNoteFires);
        {
            Rig rig;
            rig.controller.pianoTrigger (static_cast<int> (TriggerAction::stop));
            expect (rig.fired == std::vector<TriggerAction> { TriggerAction::stop });
        }

        beginTest (keyboardNotesApplied);
        {
            juce::PropertySet store;
            const auto keyboard = TriggerBindings::deviceKey (keyboardVid, keyboardPid);
            {
                TriggerBindings saved;
                saved.bindNote (TriggerAction::var2, lowestC);
                saved.savePiano (store, keyboard);
            }
            Rig rig;
            rig.controller.openKeyboard (store, keyboard);
            expectEquals (rig.applied[static_cast<size_t> (lowestC)], static_cast<int> (TriggerAction::var2));
            expect (rig.controller.keyboard() == keyboard);
        }

        beginTest (noKeyboardNoNotes);
        {
            juce::PropertySet store;
            Rig rig;
            rig.controller.bindings().bindNote (TriggerAction::var2, lowestC);
            rig.controller.openKeyboard (store, noKeyboard);
            expectEquals (rig.applied[static_cast<size_t> (lowestC)], noAction);
            expect (rig.tablesApplied > int {});
        }

        beginTest (savesBoth);
        {
            juce::PropertySet store;
            const auto keyboard = TriggerBindings::deviceKey (keyboardVid, keyboardPid);
            {
                Rig rig;
                rig.controller.openKeyboard (store, keyboard);
                rig.controller.bindings().bindKey (TriggerAction::tempoUp, letterQ);
                rig.controller.bindings().bindNote (TriggerAction::var2, lowestC);
                rig.controller.save (store);
            }
            TriggerBindings loaded;
            loaded.loadPc (store);
            loaded.loadPiano (store, keyboard);
            expect (loaded.pcKey (TriggerAction::tempoUp) == letterQ);
            expectEquals (loaded.pianoNote (TriggerAction::var2), lowestC);
        }

        beginTest (noteKeyReportedBound);
        {
            Rig rig;
            expect (rig.controller.isTriggerKey (functionOne));
            expect (! rig.controller.isTriggerKey (letterR));
            rig.onStage = false;
            expect (! rig.controller.isTriggerKey (functionOne));
        }
    }
};

static TriggerControllerTest triggerControllerTest;
