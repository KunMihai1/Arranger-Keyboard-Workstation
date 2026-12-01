#include <JuceHeader.h>
#include "MidiHandler.h"
#include "Common/TriggerBindings.h"

/*  Piano triggers (spec 2026-12-01-assignable-triggers-design): a piano key bound to an action is silent - its note-on
    reaches no listener, no synth, no chord recognition - and fires the action instead. Learn mode takes the next
    note-on for the Controls page instead of playing it. Every check has an unbound contrast so it cannot pass empty. */

namespace MidiTriggerTestValues
{
    const juce::String testName     = "MIDI trigger notes";
    const juce::String testCategory = "Unit";

    const juce::String boundNoteIsSilent    = "a bound note-on fires its action and reaches no listener, synth or chord";
    const juce::String unboundNotePlays     = "an unbound note-on plays as before";
    const juce::String boundNoteOffPasses   = "a bound note's note-off still passes (nothing can stick)";
    const juce::String learnTakesNextNote   = "learn mode takes the next note-on instead of playing it, once";
    const juce::String cancelledLearnPlays  = "after a cancelled learn the note plays";
    const juce::String clearedTableReleases = "a note is played again once its binding is gone";

    constexpr int midiChannel  = 1;
    constexpr juce::uint8 velocity = 100;
    constexpr int noteC        = 48;
    constexpr int noteE        = 52;
    constexpr int noteG        = 55;
    constexpr int blockStart   = 0;
    constexpr int blockLength  = 512;
    constexpr int noEvents     = 0;
    constexpr int oneEvent     = 1;
    constexpr int noCalls      = 0;
    constexpr int oneCall      = 1;
    constexpr int threeCalls   = 3;
    constexpr int noNoteYet    = -1;
}

using namespace MidiTriggerTestValues;

namespace
{
    struct CountingListener : public MidiHandlerListener
    {
        int noteOns {};
        int messages {};
        void noteOnReceived (int) override                         { ++noteOns; }
        void handleIncomingMessage (const juce::MidiMessage&) override { ++messages; }
    };
}

class MidiTriggerNotesTest : public juce::UnitTest
{
    struct Rig
    {
        MidiDevice device;
        MidiHandler handler { device };
        CountingListener listener;
        std::vector<int> firedActions;
        int chordChanges {};

        Rig()
        {
            handler.addListener (&listener);
            handler.setInternalSynthListening (true);
            handler.onTriggerNote  = [this] (int actionIndex) { firedActions.push_back (actionIndex); };
            handler.onChordChanged = [this] (const ArrangerChord&) { ++chordChanges; };
        }

        void bind (std::initializer_list<std::pair<int, TriggerAction>> notes)
        {
            TriggerBindings bindings;
            for (const auto& [note, action] : notes)
                bindings.bindNote (action, note);
            handler.setTriggerNotes (bindings.noteTable());
        }

        void noteOn (int note)  { handler.handleIncomingMidiMessage (nullptr, juce::MidiMessage::noteOn (midiChannel, note, velocity)); }
        void noteOff (int note) { handler.handleIncomingMidiMessage (nullptr, juce::MidiMessage::noteOff (midiChannel, note, velocity)); }

        int synthEvents()
        {
            juce::MidiBuffer block;
            handler.getNextMidiBlock (block, blockStart, blockLength);
            return block.getNumEvents();
        }
    };

public:
    MidiTriggerNotesTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        beginTest (boundNoteIsSilent);
        {
            Rig rig;
            rig.bind ({ { noteC, TriggerAction::var1 }, { noteE, TriggerAction::var2 }, { noteG, TriggerAction::var3 } });
            rig.noteOn (noteC);
            rig.noteOn (noteE);
            rig.noteOn (noteG);
            expect (rig.firedActions == std::vector<int> { static_cast<int> (TriggerAction::var1),
                                                           static_cast<int> (TriggerAction::var2),
                                                           static_cast<int> (TriggerAction::var3) });
            expectEquals (rig.listener.noteOns, noCalls);
            expectEquals (rig.listener.messages, noCalls);
            expectEquals (rig.synthEvents(), noEvents);
            expectEquals (rig.chordChanges, noCalls);
            expect (! rig.handler.heldChord().isValid());
        }

        beginTest (unboundNotePlays);
        {
            Rig rig;
            rig.bind ({});
            rig.noteOn (noteC);
            rig.noteOn (noteE);
            rig.noteOn (noteG);
            expect (rig.firedActions.empty());
            expectEquals (rig.listener.noteOns, threeCalls);
            expect (rig.synthEvents() > noEvents);
            expect (rig.handler.heldChord().isValid());
        }

        beginTest (boundNoteOffPasses);
        {
            Rig rig;
            rig.bind ({ { noteC, TriggerAction::start } });
            rig.noteOn (noteC);
            expectEquals (rig.synthEvents(), noEvents);
            rig.noteOff (noteC);
            expectEquals (rig.synthEvents(), oneEvent);
        }

        beginTest (learnTakesNextNote);
        {
            Rig rig;
            rig.bind ({});
            int learned = noNoteYet;
            int learnCalls {};
            rig.handler.beginNoteLearn ([&learned, &learnCalls] (int note) { learned = note; ++learnCalls; });
            rig.noteOn (noteE);
            expectEquals (learned, noteE);
            expectEquals (rig.listener.noteOns, noCalls);
            expectEquals (rig.synthEvents(), noEvents);
            rig.noteOn (noteG);                                   // learn is over: this one plays
            expectEquals (learnCalls, oneCall);
            expectEquals (rig.listener.noteOns, oneCall);
        }

        beginTest (cancelledLearnPlays);
        {
            Rig rig;
            rig.bind ({});
            bool learnedAnything = false;
            rig.handler.beginNoteLearn ([&learnedAnything] (int) { learnedAnything = true; });
            rig.handler.cancelNoteLearn();
            rig.noteOn (noteC);
            expect (! learnedAnything);
            expectEquals (rig.listener.noteOns, oneCall);
        }

        beginTest (clearedTableReleases);
        {
            Rig rig;
            rig.bind ({ { noteC, TriggerAction::var1 } });
            rig.bind ({});
            rig.noteOn (noteC);
            expect (rig.firedActions.empty());
            expectEquals (rig.listener.noteOns, oneCall);
        }
    }
};

static MidiTriggerNotesTest midiTriggerNotesTest;
