#pragma once

#include <JuceHeader.h>
#include <array>
#include <optional>
#include <vector>
#include "VoicePart.h"

/*  Assignable triggers (spec 2026-12-01-assignable-triggers-design): every panel action can be fired by a PC key or a
    piano key. This file is the pure model - which key / note belongs to which action, the shipped PC defaults and how
    both are saved. No UI, no device, no file of its own (the caller hands it a PropertySet). */

/** Every action a trigger can fire: one per panel button, plus Start / Stop as one toggle. */
enum class TriggerAction
{
    intro1, intro2, intro3, var1, var2, var3, var4,
    fill1, fill2, fill3, fill4, breakSection, end1, end2, end3,
    startStop, start, stop, syncStart, autoFill, rec, tempoDown, tempoUp,
    partLeft, partRight, home, styles, voices, effects, settings, chords, recorder,
    muteLead, muteBacking   // the voice track's MUTEs (spec 2026-12-11-voice-track); new actions go last: piano notes are saved by index
};

/** The Controls page's four columns (board StageControls). */
enum class TriggerGroup { introVariation, fillBreakEnd, transport, partsPages };

struct TriggerActionInfo
{
    TriggerAction action;
    juce::String  id;          ///< persisted in the settings file: never change the text
    juce::String  label;       ///< shown on the Controls page
    TriggerGroup  group;
};

namespace TriggerActions
{
    /** Every action, in the Controls page's order. */
    const std::vector<TriggerActionInfo>& all();
    const TriggerActionInfo& info (TriggerAction action);
    std::optional<TriggerAction> fromId (const juce::String& id);
    /** The voice part a MUTE action toggles; none for every other action. */
    std::optional<VoicePart> voicePartToMute (TriggerAction action);
    /** The last action: TriggerController checks a piano note's action index against it. */
    constexpr TriggerAction lastAction = TriggerAction::muteBacking;
}

class TriggerBindings
{
public:
    static constexpr int noNote        = -1;
    static constexpr int noAction      = -1;
    static constexpr int midiNoteCount = 128;

    /** For each MIDI note, the bound action's index (`static_cast<int> (action)`) or noAction. */
    using NoteTable = std::array<int, static_cast<size_t> (midiNoteCount)>;

    /** Starts with the PC defaults and no piano note. */
    TriggerBindings();

    juce::KeyPress pcKey (TriggerAction action) const;      ///< an invalid KeyPress when none
    int            pianoNote (TriggerAction action) const;  ///< noNote when none

    std::optional<TriggerAction> actionForKey (const juce::KeyPress& key) const;
    std::optional<TriggerAction> actionForNote (int note) const;

    /** Binds the key / note to the action. If another action held it, that one loses it and is returned. */
    std::optional<TriggerAction> bindKey (TriggerAction action, const juce::KeyPress& key);
    std::optional<TriggerAction> bindNote (TriggerAction action, int note);

    void clearKey (TriggerAction action);
    void clearNote (TriggerAction action);

    void resetPcToDefaults();
    void clearPiano();

    NoteTable noteTable() const;

    /** PC keys are global. A key never saved loads as its default; one cleared on purpose stays cleared. */
    void savePc (juce::PropertySet& store) const;
    void loadPc (const juce::PropertySet& store);

    /** Piano notes belong to one keyboard (deviceKey). An action with no note for that keyboard has none. */
    void savePiano (juce::PropertySet& store, const juce::String& keyboard) const;
    void loadPiano (const juce::PropertySet& store, const juce::String& keyboard);

    /** The keyboard part of the piano settings keys, from its USB vendor and product id. */
    static juce::String deviceKey (const juce::String& vendorId, const juce::String& productId);

private:
    static constexpr size_t indexPastLast = 1;
    static constexpr size_t actionCount   = static_cast<size_t> (TriggerActions::lastAction) + indexPastLast;

    std::array<juce::KeyPress, actionCount> pcKeys;
    std::array<int, actionCount> pianoNotes;
};
