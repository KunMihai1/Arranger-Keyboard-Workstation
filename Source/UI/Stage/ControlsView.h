/*
  ==============================================================================

    ControlsView.h

    The Settings page's Controls view (board StageControls, spec 2026-12-01-assignable-triggers): every panel action
    in four groups, each row "action · PC keycap · piano note". Click a box, then press the PC key or play the piano
    key you want; Esc cancels; right-click removes; Reset to defaults. The view edits the bindings it is given; the
    host saves them and hands the notes to the MIDI gate (onBindingsChanged) and runs the piano learn on the MIDI
    input (beginNoteLearn / cancelNoteLearn).

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "Common/TriggerBindings.h"
#include "StagePageWidgets.h"

/** Where everything sits, in the page content area (board StageControls, scale 1: four 265-wide columns 28 apart,
    rows 24 apart from y 36, the bottom row 22 tall at the bottom). Pure: no component. */
namespace ControlsLayout
{
    struct Row
    {
        TriggerAction action;
        juce::Rectangle<int> box;            ///< the whole row (its top line included)
        juce::Rectangle<int> name;
        juce::Rectangle<int> keycapColumn;   ///< 16 tall, centred in the row; the keycap is as wide as its text
        juce::Rectangle<int> noteColumn;
    };

    struct Layout
    {
        std::vector<juce::Rectangle<int>> columns, headings, headers;
        std::vector<Row> rows;
        juce::Rectangle<int> bottomRow;

        const Row& rowFor (TriggerAction action) const;
    };

    Layout compute (juce::Rectangle<int> contentArea, float scale);
}

/** A read-only LCD field for a page's title row (board StageControls: "Piano keys of" + the keyboard's name). It sizes
    itself from the scale, so a page frame can lay it out like its own buttons. */
class LcdReadout : public juce::Component
{
public:
    LcdReadout();
    void setText (const juce::String& newText);
    void setScale (float newScale);   ///< sets the size: the board's 170 x 22 at this scale
    void paint (juce::Graphics& g) override;

private:
    static constexpr float boardScale = 1.0f;
    juce::String text;
    float scale = boardScale;
};

class ControlsView : public juce::Component
{
public:
    enum class Input { pcKey, pianoKey };

    explicit ControlsView (TriggerBindings& bindingsToEdit);
    ~ControlsView() override;

    /** A binding changed (learned, cleared, reset): save and apply. */
    std::function<void()> onBindingsChanged;
    /** Text for the panel screen (a key moved from another action, a note key that stops sounding, ...). */
    std::function<void (const juce::String& text)> onMessage;
    /** True for a PC key that plays a note today (KeyboardListener). */
    std::function<bool (const juce::KeyPress& key)> isNoteKey;
    /** Start / stop taking the next piano note-on; the host calls back on the message thread. */
    std::function<void (std::function<void (int note)> onNote)> beginNoteLearn;
    std::function<void()> cancelNoteLearn;
    /** Asks before Reset to defaults; runs the reset when confirmed. Unset: resets straight away. */
    std::function<void (std::function<void()> reset)> confirmReset;

    /** The open MIDI keyboard's name; empty when the PC keyboard plays (no piano keys then). */
    void setKeyboard (const juce::String& keyboardName);
    juce::String keyboardLabel() const;

    void setScale (float newScale);

    void beginLearn (TriggerAction action, Input input);
    void cancelLearn();
    bool isLearning() const;
    void clearBinding (TriggerAction action, Input input);
    void resetToDefaults();

    juce::String pcText (TriggerAction action) const;
    juce::String pianoText (TriggerAction action) const;

    bool keyPressed (const juce::KeyPress& key) override;
    bool keyStateChanged (bool isKeyDown) override;
    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& event) override;
    void visibilityChanged() override;
    void focusLost (juce::Component::FocusChangeType cause) override;

private:
    struct Learning { TriggerAction action; Input input; };

    void finishLearning();
    void noteLearned (int note);
    /** After binding: names a key / note taken from another action and a PC key that stops playing its note. */
    void bound (TriggerAction action, std::optional<TriggerAction> displaced, const juce::String& what, bool stopsPlayingNote);
    juce::Rectangle<float> keycapBox (const ControlsLayout::Row& row) const;
    juce::Rectangle<float> noteBox (const ControlsLayout::Row& row) const;
    void paintRow (juce::Graphics& g, const ControlsLayout::Row& row) const;

    TriggerBindings& bindings;
    std::optional<Learning> learning;
    static constexpr int noKey = -1;
    int learnedKeyStillDown = noKey;   ///< the key just bound, until it is let go: its auto-repeat must not fire it
    int learnGeneration {};            ///< a note posted for an earlier learn is ignored
    juce::String keyboard;
    static constexpr float boardScale = 1.0f;
    float scale = boardScale;
    ControlsLayout::Layout layout;
    SegButton resetButton;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ControlsView)
};
