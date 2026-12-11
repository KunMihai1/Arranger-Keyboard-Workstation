#include <JuceHeader.h>
#include "UI/Stage/ControlsView.h"

/*  The Settings page's Controls view (board StageControls, spec 2026-12-01-assignable-triggers-design): four groups of
    rows "action · PC keycap · piano note". Click a box, then press the PC key / play the piano key; Esc cancels;
    right-click clears; Reset to defaults. Layout numbers are the board's at scale 1, relative to the page content. */

namespace ControlsViewTestValues
{
    const juce::String testName     = "Controls view";
    const juce::String testCategory = "Unit";

    const juce::String layoutLikeBoard   = "at scale 1 the columns, rows and boxes sit where the board has them";
    const juce::String layoutScales      = "the layout scales with the page";
    const juce::String boxTexts          = "boxes show the key / note, a dash when empty, Press... / Play... while learning";
    const juce::String learnPcKey        = "click a PC box then press a key: it is bound and saved once";
    const juce::String movedKeyIsNamed   = "a key taken from another action says so";
    const juce::String noteKeyWarns      = "binding a PC note key warns that it stops sounding";
    const juce::String escapeCancels     = "Esc cancels learning and changes nothing; without learning Esc passes on";
    const juce::String learnPianoNote    = "click a piano box then play a key: it is bound";
    const juce::String noKeyboardNoLearn = "with no MIDI keyboard a piano box explains instead of learning";
    const juce::String clearAndReset     = "right-click clears a box; Reset restores the PC defaults and clears the piano";
    const juce::String hidingCancels     = "leaving the view stops a piano learn";
    const juce::String heldKeySwallowed  = "the key just learned, still held, does not fire on auto-repeat (review)";
    const juce::String lateNoteIgnored   = "a note for an earlier learn does not land on the box learning now (review)";
    const juce::String twoPartsJoined    = "a moved note key's two messages are joined by a middle dot, not mis-decoded bytes";
    constexpr int lowestD = 26;

    constexpr float referenceScale = 1.0f;
    constexpr float ownerScale     = 1.6f;
    constexpr int   boardContentWidth  = 1144;
    constexpr int   boardContentHeight = 296;
    constexpr int   columnWidth    = 265;
    constexpr int   columnGap      = 28;
    constexpr int   firstRowTop    = 36;
    constexpr int   rowPitch       = 24;
    constexpr int   keycapLeft     = 145;
    constexpr int   noteLeft       = 217;
    constexpr int   boxHeight      = 16;
    constexpr int   bottomRowHeight = 22;
    constexpr int   tolerance      = 1;
    constexpr size_t secondColumn  = 1;
    constexpr size_t fourColumns   = 4;

    const juce::KeyPress functionOne { juce::KeyPress::F1Key };
    const juce::KeyPress letterQ     { 'Q' };
    const juce::KeyPress spaceBar    { juce::KeyPress::spaceKey };
    const juce::KeyPress comma       { ',' };
    const juce::KeyPress escape      { juce::KeyPress::escapeKey };

    const juce::String functionOneText = "F1";
    const juce::String spaceText       = "Space";
    const juce::String commaText       = ",";
    const char* const  emptyTextUtf8 = "\xe2\x80\x94";   // em dash
    const juce::String emptyText { juce::String::fromUTF8 (emptyTextUtf8) };
    const char* const  pressTextUtf8 = "Press\xe2\x80\xa6";
    const juce::String pressText { juce::String::fromUTF8 (pressTextUtf8) };
    const char* const  playTextUtf8 = "Play\xe2\x80\xa6";
    const juce::String playText { juce::String::fromUTF8 (playTextUtf8) };
    const juce::String lowestCText     = "C1";
    const char* const  middleDotSeparatorUtf8 = " \xc2\xb7 ";
    const juce::String middleDotSeparator { juce::String::fromUTF8 (middleDotSeparatorUtf8) };   // mis-decoded it reads " A-circumflex + middle dot "

    const juce::String keyboardName = "USB MIDI keyboard";
    constexpr int lowestC = 24;
    constexpr int noCalls = 0;
    constexpr int oneCall = 1;
}

using namespace ControlsViewTestValues;

class ControlsViewTest : public juce::UnitTest
{
    struct Rig
    {
        TriggerBindings bindings;
        ControlsView view { bindings };
        int changes {};
        juce::StringArray messages;
        int learnRequests {};
        int learnCancels {};
        std::function<void (int)> pendingNote;

        explicit Rig (bool withKeyboard = true)
        {
            view.onBindingsChanged = [this] { ++changes; };
            view.onMessage         = [this] (const juce::String& text) { messages.add (text); };
            view.isNoteKey         = [] (const juce::KeyPress& key) { return key == letterQ; };   // pretend Q plays a note
            view.beginNoteLearn    = [this] (std::function<void (int)> onNote) { ++learnRequests; pendingNote = std::move (onNote); };
            view.cancelNoteLearn   = [this] { ++learnCancels; };
            view.setKeyboard (withKeyboard ? keyboardName : juce::String());
        }
    };

public:
    ControlsViewTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        beginTest (layoutLikeBoard);
        {
            const auto layout = ControlsLayout::compute ({ boardContentWidth, boardContentHeight }, referenceScale);
            expectEquals (static_cast<int> (layout.columns.size()), static_cast<int> (fourColumns));
            expectEquals (layout.columns.front().getWidth(), columnWidth);
            expectEquals (layout.columns[secondColumn].getX(), columnWidth + columnGap);
            const auto& firstRow = layout.rowFor (TriggerAction::intro1);
            expectEquals (firstRow.box.getY(), firstRowTop);
            expectEquals (layout.rowFor (TriggerAction::intro2).box.getY(), firstRowTop + rowPitch);
            expectEquals (firstRow.keycapColumn.getX(), keycapLeft);
            expectEquals (firstRow.noteColumn.getX(), noteLeft);
            expectEquals (firstRow.keycapColumn.getHeight(), boxHeight);
            expectEquals (layout.bottomRow.getBottom(), boardContentHeight);
            expectEquals (layout.bottomRow.getHeight(), bottomRowHeight);
            expect (layout.rowFor (TriggerAction::recorder).box.getBottom() < layout.bottomRow.getY());
            // The transport column holds 10 rows since the voice MUTEs: its last keycap and note box stay above the hint row.
            expect (layout.rowFor (TriggerAction::muteBacking).keycapColumn.getBottom() <= layout.bottomRow.getY());
            expect (layout.rowFor (TriggerAction::muteBacking).noteColumn.getBottom() <= layout.bottomRow.getY());
            expect (layout.rowFor (TriggerAction::fill1).box.getX() == layout.columns[secondColumn].getX());
        }

        beginTest (layoutScales);
        {
            const auto layout = ControlsLayout::compute ({ juce::roundToInt (boardContentWidth * ownerScale),
                                                           juce::roundToInt (boardContentHeight * ownerScale) }, ownerScale);
            expectWithinAbsoluteError (layout.columns.front().getWidth(), juce::roundToInt (columnWidth * ownerScale), tolerance);
            expectWithinAbsoluteError (layout.rowFor (TriggerAction::intro2).box.getY(),
                                       juce::roundToInt ((firstRowTop + rowPitch) * ownerScale), tolerance);
        }

        beginTest (boxTexts);
        {
            Rig rig;
            rig.bindings.bindNote (TriggerAction::var1, lowestC);
            expect (rig.view.pcText (TriggerAction::var1) == functionOneText);
            expect (rig.view.pcText (TriggerAction::startStop) == spaceText);
            expect (rig.view.pcText (TriggerAction::end3) == commaText);
            expect (rig.view.pcText (TriggerAction::tempoUp) == emptyText);
            expect (rig.view.pianoText (TriggerAction::var1) == lowestCText);
            expect (rig.view.pianoText (TriggerAction::var2) == emptyText);
            rig.view.beginLearn (TriggerAction::fill3, ControlsView::Input::pcKey);
            expect (rig.view.pcText (TriggerAction::fill3) == pressText);
            rig.view.beginLearn (TriggerAction::fill3, ControlsView::Input::pianoKey);
            expect (rig.view.pianoText (TriggerAction::fill3) == playText);
            expect (rig.view.pcText (TriggerAction::fill3) != pressText);   // one box learns at a time
        }

        beginTest (learnPcKey);
        {
            Rig rig;
            rig.view.beginLearn (TriggerAction::tempoUp, ControlsView::Input::pcKey);
            expect (rig.view.keyPressed (comma));                            // taken from End 3
            expect (rig.bindings.pcKey (TriggerAction::tempoUp) == comma);
            expectEquals (rig.changes, oneCall);
            expect (! rig.view.isLearning());
        }

        beginTest (movedKeyIsNamed);
        {
            Rig rig;
            rig.view.beginLearn (TriggerAction::tempoUp, ControlsView::Input::pcKey);
            rig.view.keyPressed (functionOne);
            expectEquals (rig.messages.size(), oneCall);
            expect (rig.messages[int {}].contains (TriggerActions::info (TriggerAction::var1).label), rig.messages[int {}]);
            expect (! rig.bindings.pcKey (TriggerAction::var1).isValid());
        }

        beginTest (noteKeyWarns);
        {
            Rig rig;
            rig.view.beginLearn (TriggerAction::tempoUp, ControlsView::Input::pcKey);
            rig.view.keyPressed (letterQ);
            expect (rig.bindings.pcKey (TriggerAction::tempoUp) == letterQ);
            expectEquals (rig.messages.size(), oneCall);
        }

        beginTest (escapeCancels);
        {
            Rig rig;
            expect (! rig.view.keyPressed (escape));                        // not learning: the page handles Esc
            rig.view.beginLearn (TriggerAction::var1, ControlsView::Input::pcKey);
            expect (rig.view.keyPressed (escape));
            expect (rig.bindings.pcKey (TriggerAction::var1) == functionOne);
            expectEquals (rig.changes, noCalls);
            expect (! rig.view.isLearning());

            rig.view.beginLearn (TriggerAction::var1, ControlsView::Input::pianoKey);
            expect (rig.view.keyPressed (escape));
            expectEquals (rig.learnCancels, oneCall);
        }

        beginTest (learnPianoNote);
        {
            Rig rig;
            rig.view.beginLearn (TriggerAction::var2, ControlsView::Input::pianoKey);
            expectEquals (rig.learnRequests, oneCall);
            expect (rig.pendingNote != nullptr);
            if (rig.pendingNote != nullptr)
                rig.pendingNote (lowestC);
            expectEquals (rig.bindings.pianoNote (TriggerAction::var2), lowestC);
            expectEquals (rig.changes, oneCall);
            expect (! rig.view.isLearning());
        }

        beginTest (noKeyboardNoLearn);
        {
            Rig rig { false };
            rig.view.beginLearn (TriggerAction::var2, ControlsView::Input::pianoKey);
            expectEquals (rig.learnRequests, noCalls);
            expectEquals (rig.messages.size(), oneCall);
            expect (! rig.view.isLearning());
        }

        beginTest (clearAndReset);
        {
            Rig rig;
            rig.bindings.bindNote (TriggerAction::var2, lowestC);
            rig.view.clearBinding (TriggerAction::var1, ControlsView::Input::pcKey);
            expect (! rig.bindings.pcKey (TriggerAction::var1).isValid());
            rig.view.resetToDefaults();
            expect (rig.bindings.pcKey (TriggerAction::var1) == functionOne);
            expect (rig.bindings.pcKey (TriggerAction::startStop) == spaceBar);
            expectEquals (rig.bindings.pianoNote (TriggerAction::var2), TriggerBindings::noNote);
            expect (rig.changes > oneCall);
        }

        beginTest (heldKeySwallowed);
        {
            Rig rig;
            rig.view.beginLearn (TriggerAction::tempoUp, ControlsView::Input::pcKey);
            expect (rig.view.keyPressed (letterQ));
            expect (rig.view.keyPressed (letterQ));                         // the same press repeating: kept here
            rig.view.keyStateChanged (false);                               // let go (Q is not physically down here)
            expect (! rig.view.keyPressed (letterQ));                       // a new press goes on to the triggers
        }

        beginTest (lateNoteIgnored);
        {
            Rig rig;
            rig.view.beginLearn (TriggerAction::var2, ControlsView::Input::pianoKey);
            const auto earlierLearn = rig.pendingNote;
            rig.view.beginLearn (TriggerAction::var3, ControlsView::Input::pianoKey);
            if (earlierLearn != nullptr)
                earlierLearn (lowestC);                                     // arrives late, for Var 2's learn
            expectEquals (rig.bindings.pianoNote (TriggerAction::var3), TriggerBindings::noNote);
            expectEquals (rig.bindings.pianoNote (TriggerAction::var2), TriggerBindings::noNote);
            if (rig.pendingNote != nullptr)
                rig.pendingNote (lowestD);
            expectEquals (rig.bindings.pianoNote (TriggerAction::var3), lowestD);
        }

        beginTest (twoPartsJoined);
        {
            Rig rig;
            rig.view.isNoteKey = [] (const juce::KeyPress& key) { return key == functionOne; };   // F1: Var 1's key and a note key
            rig.view.beginLearn (TriggerAction::tempoUp, ControlsView::Input::pcKey);
            rig.view.keyPressed (functionOne);
            expectEquals (rig.messages.size(), oneCall);
            expect (rig.messages[int {}].contains (middleDotSeparator), rig.messages[int {}]);
        }

        beginTest (hidingCancels);
        {
            Rig rig;
            rig.view.beginLearn (TriggerAction::var2, ControlsView::Input::pianoKey);
            rig.view.cancelLearn();
            expectEquals (rig.learnCancels, oneCall);
            expect (! rig.view.isLearning());
        }
    }
};

static ControlsViewTest controlsViewTest;
