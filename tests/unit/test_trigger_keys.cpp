#include <JuceHeader.h>
#include "Common/TriggerKeyRouter.h"
#include "keyListener.h"
#include "MidiHandler.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX 1
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN 1
 #endif
 #include <windows.h>
#endif

/*  PC-key triggers (spec 2026-12-01-assignable-triggers-design): a bound key fires its action once per press (the
    key's auto-repeat does nothing until it is let go), never while a text field has the keyboard focus, and a bound
    note key no longer starts its note. */

namespace TriggerKeyTestValues
{
    const juce::String testName     = "Trigger keys";
    const juce::String testCategory = "Unit";

    const juce::String firesOncePerPress    = "a bound key fires once per press; auto-repeat waits for the release";
    const juce::String unboundKeyDoesNothing = "an unbound key fires nothing";
    const juce::String textFocusBlocks      = "nothing fires while a text field has the keyboard focus";
    const juce::String reportsBoundKeys     = "the router tells which keys are bound";
    const juce::String boundNoteKeyIsSilent = "a bound PC note key starts no note; an unbound one still plays";
    const juce::String forgottenKeysFireAgain = "after the app loses the focus held keys are forgotten (review: a release missed in the background swallowed the next press)";

    const juce::KeyPress functionOne { juce::KeyPress::F1Key };
    const juce::KeyPress letterR     { 'R' };

    constexpr int scanCodeA     = 0x1E;   // the first PC note key (KeyboardListener), by position
    constexpr int scanCodeS     = 0x1F;
    constexpr int usCharacterA  = 'A';
    constexpr int usCharacterS  = 'S';
    constexpr int currentThread = 0;      // GetKeyboardLayout(0): the calling thread's layout
    constexpr int noNotes       = 0;
    constexpr int oneNote       = 1;
}

using namespace TriggerKeyTestValues;

namespace
{
    /** The key press JUCE hands keyPressed() for the key at this position under the active layout. */
    juce::KeyPress pcKeyAt ([[maybe_unused]] int scanCode, [[maybe_unused]] int usCharacter)
    {
       #if JUCE_WINDOWS
        const auto layout = GetKeyboardLayout (currentThread);
        const auto virtualKey = MapVirtualKeyExW (static_cast<UINT> (scanCode), MAPVK_VSC_TO_VK, layout);
        return juce::KeyPress (static_cast<int> (LOWORD (MapVirtualKeyExW (virtualKey, MAPVK_VK_TO_CHAR, layout))));
       #else
        return juce::KeyPress (usCharacter);
       #endif
    }

    struct NoteCounter : public MidiHandlerListener
    {
        int noteOns {};
        void noteOnReceived (int) override { ++noteOns; }
    };
}

class TriggerKeysTest : public juce::UnitTest
{
public:
    TriggerKeysTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        beginTest (firesOncePerPress);
        {
            TriggerBindings bindings;
            TriggerKeyRouter router { bindings };
            bool keyHeld = true;
            auto isDown = [&keyHeld] (int) { return keyHeld; };

            expect (router.keyDown (functionOne, false) == TriggerAction::var1);
            expect (! router.keyDown (functionOne, false).has_value());   // auto-repeat
            router.keysChanged (isDown);
            expect (! router.keyDown (functionOne, false).has_value());   // still held
            keyHeld = false;
            router.keysChanged (isDown);
            expect (router.keyDown (functionOne, false) == TriggerAction::var1);
        }

        beginTest (unboundKeyDoesNothing);
        {
            TriggerBindings bindings;
            TriggerKeyRouter router { bindings };
            expect (! router.keyDown (letterR, false).has_value());
        }

        beginTest (textFocusBlocks);
        {
            TriggerBindings bindings;
            TriggerKeyRouter router { bindings };
            expect (! router.keyDown (functionOne, true).has_value());
            expect (router.keyDown (functionOne, false) == TriggerAction::var1);   // the typed press was not remembered
        }

        beginTest (reportsBoundKeys);
        {
            TriggerBindings bindings;
            TriggerKeyRouter router { bindings };
            expect (router.isBound (functionOne));
            expect (! router.isBound (letterR));
            bindings.bindKey (TriggerAction::tempoUp, letterR);   // the router reads the live bindings
            expect (router.isBound (letterR));
        }

        beginTest (forgottenKeysFireAgain);
        {
            TriggerBindings bindings;
            TriggerKeyRouter router { bindings };
            expect (router.keyDown (functionOne, false) == TriggerAction::var1);
            router.forgetHeldKeys();
            expect (router.keyDown (functionOne, false) == TriggerAction::var1);
        }

        beginTest (boundNoteKeyIsSilent);
        {
            const auto noteKey      = pcKeyAt (scanCodeA, usCharacterA);
            const auto otherNoteKey = pcKeyAt (scanCodeS, usCharacterS);

            TriggerBindings bindings;
            bindings.bindKey (TriggerAction::tempoUp, noteKey);
            TriggerKeyRouter router { bindings };

            MidiDevice device;
            MidiHandler handler (device);
            NoteCounter counter;
            handler.addListener (&counter);
            KeyboardListener listener (handler);
            listener.setIsKeyboardInput (true);
            listener.isTriggerKey = [&router] (const juce::KeyPress& key) { return router.isBound (key); };

            listener.keyPressed (noteKey, nullptr);
            expectEquals (counter.noteOns, noNotes);
            listener.keyPressed (otherNoteKey, nullptr);
            expectEquals (counter.noteOns, oneNote);
        }
    }
};

static TriggerKeysTest triggerKeysTest;
