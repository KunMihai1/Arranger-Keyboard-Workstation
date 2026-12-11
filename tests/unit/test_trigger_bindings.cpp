#include <JuceHeader.h>
#include "Common/TriggerBindings.h"

/*  Assignable triggers (spec docs/superpowers/specs/2026-12-01-assignable-triggers-design.md): every panel action can be
    fired by a PC key or a piano key. TriggerBindings is the pure model: which key / note belongs to which action,
    the shipped PC defaults, and how both are saved. */

namespace TriggerBindingsTestValues
{
    const juce::String testName     = "Trigger bindings";
    const juce::String testCategory = "Unit";

    const juce::String everyActionListedOnce   = "every action is listed once, with a unique id, a label and a group";
    const juce::String defaultsAsSpecified     = "the PC defaults are the specified keys and no piano note is bound";
    const juce::String defaultsAvoidNoteKeys   = "no default PC key is a note key or an octave key";
    const juce::String bindAndLookUp           = "a bound key and note lead back to their action";
    const juce::String bindingMovesTheKey      = "binding a key another action holds moves it and names that action";
    const juce::String clearRemovesBinding     = "clearing leaves the action without a key or note";
    const juce::String noteTableMatches        = "the note table maps exactly the bound notes";
    const juce::String pcRoundTrip             = "PC keys survive a save and load, including a key cleared on purpose";
    const juce::String missingPcKeyIsDefault   = "a PC key never saved loads as its default";
    const juce::String pianoPerKeyboard        = "piano notes are saved per keyboard and load only for that keyboard";
    const juce::String resetRestoresDefaults   = "reset restores the PC defaults";
    const juce::String voiceMutes              = "MUTE LEAD / MUTE BACKING: transport actions, saved as muteLead / muteBacking, no default key, each toggles its part";
    const juce::String muteLeadId              = "muteLead";
    const juce::String muteBackingId           = "muteBacking";
    constexpr int previousLastAction = 31;   // recorder: the actions before the voice track keep their indices

    const juce::String firstKeyboardVid  = "0499";
    const juce::String firstKeyboardPid  = "1622";
    const juce::String secondKeyboardVid = "0944";
    const juce::String secondKeyboardPid = "0117";

    constexpr int lowestC        = 24;    // C1
    constexpr int lowestD        = 26;    // D1
    constexpr int unboundNote    = 30;
    constexpr int noNote         = TriggerBindings::noNote;
    constexpr int noAction       = TriggerBindings::noAction;
    constexpr int midiNoteCount  = TriggerBindings::midiNoteCount;
    constexpr int expectedActionCount = 34;
    constexpr int boundNoteCount = 2;


    // Keys as JUCE reports them (letters by their upper-case code).
    const juce::KeyPress digitOne  { '1' };
    const juce::KeyPress digitFour { '4' };
    const juce::KeyPress digitFive { '5' };
    const juce::KeyPress letterC   { 'C' };
    const juce::KeyPress letterB   { 'B' };
    const juce::KeyPress letterN   { 'N' };
    const juce::KeyPress comma     { ',' };
    const juce::KeyPress letterQ   { 'Q' };
    const juce::KeyPress letterR   { 'R' };
    const juce::KeyPress functionOne  { juce::KeyPress::F1Key };
    const juce::KeyPress functionFour { juce::KeyPress::F4Key };
    const juce::KeyPress spaceBar     { juce::KeyPress::spaceKey };

    // The PC keyboard's note keys (KeyboardListener) and its octave keys (MainComponent): no default may use them.
    const juce::String keysThatPlayOrShift = "AWSEDFTGYHUJKOLP;'ZX";
}

using namespace TriggerBindingsTestValues;

class TriggerBindingsTest : public juce::UnitTest
{
public:
    TriggerBindingsTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        beginTest (everyActionListedOnce);
        {
            const auto& actions = TriggerActions::all();
            expectEquals (static_cast<int> (actions.size()), expectedActionCount);
            juce::StringArray ids;
            for (const auto& entry : actions)
            {
                expect (entry.id.isNotEmpty());
                expect (entry.label.isNotEmpty());
                expect (! ids.contains (entry.id));
                ids.add (entry.id);
                expect (TriggerActions::info (entry.action).id == entry.id);
                expect (TriggerActions::fromId (entry.id) == entry.action);
            }
        }

        beginTest (defaultsAsSpecified);
        {
            const TriggerBindings bindings;
            expect (bindings.pcKey (TriggerAction::var1) == functionOne);
            expect (bindings.pcKey (TriggerAction::var4) == functionFour);
            expect (bindings.pcKey (TriggerAction::fill1) == digitOne);
            expect (bindings.pcKey (TriggerAction::fill4) == digitFour);
            expect (bindings.pcKey (TriggerAction::breakSection) == digitFive);
            expect (bindings.pcKey (TriggerAction::intro1) == letterC);
            expect (bindings.pcKey (TriggerAction::intro3) == letterB);
            expect (bindings.pcKey (TriggerAction::end1) == letterN);
            expect (bindings.pcKey (TriggerAction::end3) == comma);
            expect (bindings.pcKey (TriggerAction::startStop) == spaceBar);
            expect (! bindings.pcKey (TriggerAction::tempoUp).isValid());
            for (const auto& entry : TriggerActions::all())
                expectEquals (bindings.pianoNote (entry.action), noNote);
        }

        beginTest (voiceMutes);
        {
            expect (TriggerActions::fromId (muteLeadId) == TriggerAction::muteLead);
            expect (TriggerActions::fromId (muteBackingId) == TriggerAction::muteBacking);
            expect (TriggerActions::info (TriggerAction::muteLead).group == TriggerGroup::transport);
            expect (TriggerActions::info (TriggerAction::muteBacking).group == TriggerGroup::transport);
            expectEquals (static_cast<int> (TriggerAction::recorder), previousLastAction);
            const TriggerBindings bindings;
            expect (! bindings.pcKey (TriggerAction::muteLead).isValid());
            expect (! bindings.pcKey (TriggerAction::muteBacking).isValid());
            expect (TriggerActions::voicePartToMute (TriggerAction::muteLead) == VoicePart::lead);
            expect (TriggerActions::voicePartToMute (TriggerAction::muteBacking) == VoicePart::backing);
            for (const auto& entry : TriggerActions::all())
                if (entry.action != TriggerAction::muteLead && entry.action != TriggerAction::muteBacking)
                    expect (! TriggerActions::voicePartToMute (entry.action).has_value());
        }

        beginTest (defaultsAvoidNoteKeys);
        {
            const TriggerBindings bindings;
            for (const auto& entry : TriggerActions::all())
            {
                const auto key = bindings.pcKey (entry.action);
                if (key.isValid())
                    expect (! keysThatPlayOrShift.containsChar (static_cast<juce::juce_wchar> (key.getKeyCode())), entry.id);
            }
        }

        beginTest (bindAndLookUp);
        {
            TriggerBindings bindings;
            expect (! bindings.bindKey (TriggerAction::tempoUp, letterQ).has_value());
            expect (! bindings.bindNote (TriggerAction::var1, lowestC).has_value());
            expect (bindings.actionForKey (letterQ) == TriggerAction::tempoUp);
            expect (bindings.actionForNote (lowestC) == TriggerAction::var1);
            expect (! bindings.actionForNote (unboundNote).has_value());
            expect (! bindings.actionForKey (letterR).has_value());
        }

        beginTest (bindingMovesTheKey);
        {
            TriggerBindings bindings;
            expect (bindings.bindKey (TriggerAction::tempoUp, functionOne) == TriggerAction::var1);
            expect (! bindings.pcKey (TriggerAction::var1).isValid());
            expect (bindings.actionForKey (functionOne) == TriggerAction::tempoUp);

            bindings.bindNote (TriggerAction::var1, lowestC);
            expect (bindings.bindNote (TriggerAction::var2, lowestC) == TriggerAction::var1);
            expectEquals (bindings.pianoNote (TriggerAction::var1), noNote);
            expect (bindings.actionForNote (lowestC) == TriggerAction::var2);

            expect (! bindings.bindNote (TriggerAction::var2, lowestC).has_value());   // its own note: nothing moves
        }

        beginTest (clearRemovesBinding);
        {
            TriggerBindings bindings;
            bindings.bindNote (TriggerAction::start, lowestC);
            bindings.clearKey (TriggerAction::var1);
            bindings.clearNote (TriggerAction::start);
            expect (! bindings.pcKey (TriggerAction::var1).isValid());
            expect (! bindings.actionForKey (functionOne).has_value());
            expect (! bindings.actionForNote (lowestC).has_value());
        }

        beginTest (noteTableMatches);
        {
            TriggerBindings bindings;
            bindings.bindNote (TriggerAction::var1, lowestC);
            bindings.bindNote (TriggerAction::stop, lowestD);
            const auto table = bindings.noteTable();
            int bound {};
            for (int note {}; note < midiNoteCount; ++note)
                if (table[static_cast<size_t> (note)] != noAction)
                    ++bound;
            expectEquals (bound, boundNoteCount);
            expectEquals (table[static_cast<size_t> (lowestC)], static_cast<int> (TriggerAction::var1));
            expectEquals (table[static_cast<size_t> (lowestD)], static_cast<int> (TriggerAction::stop));
        }

        beginTest (pcRoundTrip);
        {
            juce::PropertySet store;
            TriggerBindings saved;
            saved.bindKey (TriggerAction::tempoUp, letterQ);
            saved.bindKey (TriggerAction::rec, comma);            // moves it off End 3
            saved.clearKey (TriggerAction::intro1);
            saved.savePc (store);

            TriggerBindings loaded;
            loaded.loadPc (store);
            for (const auto& entry : TriggerActions::all())
                expect (loaded.pcKey (entry.action) == saved.pcKey (entry.action), entry.id);
            expect (! loaded.pcKey (TriggerAction::intro1).isValid());          // cleared stays cleared
            expect (! loaded.pcKey (TriggerAction::end3).isValid());
        }

        beginTest (missingPcKeyIsDefault);
        {
            juce::PropertySet emptyStore;
            TriggerBindings loaded;
            loaded.clearKey (TriggerAction::var1);
            loaded.loadPc (emptyStore);
            expect (loaded.pcKey (TriggerAction::var1) == functionOne);
        }

        beginTest (pianoPerKeyboard);
        {
            juce::PropertySet store;
            const auto firstKeyboard  = TriggerBindings::deviceKey (firstKeyboardVid, firstKeyboardPid);
            const auto secondKeyboard = TriggerBindings::deviceKey (secondKeyboardVid, secondKeyboardPid);

            TriggerBindings saved;
            saved.bindNote (TriggerAction::var1, lowestC);
            saved.bindNote (TriggerAction::stop, lowestD);
            saved.savePiano (store, firstKeyboard);
            saved.clearNote (TriggerAction::stop);
            saved.savePiano (store, firstKeyboard);                            // a cleared note is removed from the file

            TriggerBindings loaded;
            loaded.loadPiano (store, firstKeyboard);
            expectEquals (loaded.pianoNote (TriggerAction::var1), lowestC);
            expectEquals (loaded.pianoNote (TriggerAction::stop), noNote);

            loaded.loadPiano (store, secondKeyboard);                          // another keyboard: nothing bound
            expectEquals (loaded.pianoNote (TriggerAction::var1), noNote);
        }

        beginTest (resetRestoresDefaults);
        {
            TriggerBindings bindings;
            bindings.bindKey (TriggerAction::tempoUp, functionOne);
            bindings.clearKey (TriggerAction::startStop);
            bindings.resetPcToDefaults();
            expect (bindings.pcKey (TriggerAction::var1) == functionOne);
            expect (bindings.pcKey (TriggerAction::startStop) == spaceBar);
            expect (! bindings.pcKey (TriggerAction::tempoUp).isValid());
        }
    }
};

static TriggerBindingsTest triggerBindingsTest;
