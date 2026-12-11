#include "TriggerBindings.h"

namespace
{
    // Persisted action ids: they are settings keys, never change the text.
    namespace ActionIds
    {
        const juce::String intro1 = "intro1";
        const juce::String intro2 = "intro2";
        const juce::String intro3 = "intro3";
        const juce::String var1 = "var1";
        const juce::String var2 = "var2";
        const juce::String var3 = "var3";
        const juce::String var4 = "var4";
        const juce::String fill1 = "fill1";
        const juce::String fill2 = "fill2";
        const juce::String fill3 = "fill3";
        const juce::String fill4 = "fill4";
        const juce::String breakSection = "break";
        const juce::String end1 = "end1";
        const juce::String end2 = "end2";
        const juce::String end3 = "end3";
        const juce::String startStop = "startStop";
        const juce::String start = "start";
        const juce::String stop = "stop";
        const juce::String syncStart = "syncStart";
        const juce::String autoFill = "autoFill";
        const juce::String rec = "rec";
        const juce::String tempoDown = "tempoDown";
        const juce::String tempoUp = "tempoUp";
        const juce::String partLeft = "partLeft";
        const juce::String partRight = "partRight";
        const juce::String home = "home";
        const juce::String styles = "styles";
        const juce::String voices = "voices";
        const juce::String effects = "effects";
        const juce::String settings = "settings";
        const juce::String chords = "chords";
        const juce::String recorder = "recorder";
        const juce::String muteLead = "muteLead";
        const juce::String muteBacking = "muteBacking";
    }

    namespace Labels
    {
        const juce::String intro1 = "Intro 1";
        const juce::String intro2 = "Intro 2";
        const juce::String intro3 = "Intro 3";
        const juce::String var1 = "Var 1";
        const juce::String var2 = "Var 2";
        const juce::String var3 = "Var 3";
        const juce::String var4 = "Var 4";
        const juce::String fill1 = "Fill 1";
        const juce::String fill2 = "Fill 2";
        const juce::String fill3 = "Fill 3";
        const juce::String fill4 = "Fill 4";
        const juce::String breakSection = "Break";
        const juce::String end1 = "End 1";
        const juce::String end2 = "End 2";
        const juce::String end3 = "End 3";
        const juce::String startStop = "Start / Stop";
        const juce::String start = "Start";
        const juce::String stop = "Stop";
        const juce::String syncStart = "Sync Start";
        const juce::String autoFill = "Auto Fill";
        const juce::String rec = "Rec";
        const char* const  tempoDownUtf8 = "Tempo \xe2\x88\x92";   // U+2212 minus, as on the panel
        const juce::String tempoUp = "Tempo +";
        const juce::String partLeft = "Part left";
        const juce::String partRight = "Part right";
        const juce::String home = "Home";
        const juce::String styles = "Styles";
        const juce::String voices = "Voices";
        const juce::String effects = "Effects";
        const juce::String settings = "Settings";
        const juce::String chords = "Chords";
        const juce::String recorder = "Recorder";
        const juce::String muteLead = "Mute lead";
        const juce::String muteBacking = "Mute backing";
    }

    // Settings keys: "Trigger.Pc.<id>" (global), "Trigger.Piano.<keyboard>.<id>" (per keyboard).
    const juce::String pcKeyPrefix      = "Trigger.Pc.";
    const juce::String pianoKeyPrefix   = "Trigger.Piano.";
    const juce::String keySeparator     = ".";
    const juce::String deviceSeparator  = "_";

    // Shipped PC keys (spec decision 3). None is a note key (KeyboardListener) or Z / X (octave down / up).
    constexpr int fillOneKey   = '1';
    constexpr int fillTwoKey   = '2';
    constexpr int fillThreeKey = '3';
    constexpr int fillFourKey  = '4';
    constexpr int breakKey     = '5';
    constexpr int introOneKey   = 'C';
    constexpr int introTwoKey   = 'V';
    constexpr int introThreeKey = 'B';
    constexpr int endOneKey   = 'N';
    constexpr int endTwoKey   = 'M';
    constexpr int endThreeKey = ',';

    const std::vector<TriggerActionInfo>& actionTable()
    {
        using Group = TriggerGroup;
        using Action = TriggerAction;
        static const std::vector<TriggerActionInfo> table
        {
            { Action::intro1, ActionIds::intro1, Labels::intro1, Group::introVariation },
            { Action::intro2, ActionIds::intro2, Labels::intro2, Group::introVariation },
            { Action::intro3, ActionIds::intro3, Labels::intro3, Group::introVariation },
            { Action::var1,   ActionIds::var1,   Labels::var1,   Group::introVariation },
            { Action::var2,   ActionIds::var2,   Labels::var2,   Group::introVariation },
            { Action::var3,   ActionIds::var3,   Labels::var3,   Group::introVariation },
            { Action::var4,   ActionIds::var4,   Labels::var4,   Group::introVariation },
            { Action::fill1,  ActionIds::fill1,  Labels::fill1,  Group::fillBreakEnd },
            { Action::fill2,  ActionIds::fill2,  Labels::fill2,  Group::fillBreakEnd },
            { Action::fill3,  ActionIds::fill3,  Labels::fill3,  Group::fillBreakEnd },
            { Action::fill4,  ActionIds::fill4,  Labels::fill4,  Group::fillBreakEnd },
            { Action::breakSection, ActionIds::breakSection, Labels::breakSection, Group::fillBreakEnd },
            { Action::end1,   ActionIds::end1,   Labels::end1,   Group::fillBreakEnd },
            { Action::end2,   ActionIds::end2,   Labels::end2,   Group::fillBreakEnd },
            { Action::end3,   ActionIds::end3,   Labels::end3,   Group::fillBreakEnd },
            { Action::startStop, ActionIds::startStop, Labels::startStop, Group::transport },
            { Action::start,     ActionIds::start,     Labels::start,     Group::transport },
            { Action::stop,      ActionIds::stop,      Labels::stop,      Group::transport },
            { Action::syncStart, ActionIds::syncStart, Labels::syncStart, Group::transport },
            { Action::autoFill,  ActionIds::autoFill,  Labels::autoFill,  Group::transport },
            { Action::rec,       ActionIds::rec,       Labels::rec,       Group::transport },
            { Action::tempoDown, ActionIds::tempoDown, juce::String::fromUTF8 (Labels::tempoDownUtf8), Group::transport },
            { Action::tempoUp,   ActionIds::tempoUp,   Labels::tempoUp,   Group::transport },
            { Action::partLeft,  ActionIds::partLeft,  Labels::partLeft,  Group::partsPages },
            { Action::partRight, ActionIds::partRight, Labels::partRight, Group::partsPages },
            { Action::home,      ActionIds::home,      Labels::home,      Group::partsPages },
            { Action::styles,    ActionIds::styles,    Labels::styles,    Group::partsPages },
            { Action::voices,    ActionIds::voices,    Labels::voices,    Group::partsPages },
            { Action::effects,   ActionIds::effects,   Labels::effects,   Group::partsPages },
            { Action::settings,  ActionIds::settings,  Labels::settings,  Group::partsPages },
            { Action::chords,    ActionIds::chords,    Labels::chords,    Group::partsPages },
            { Action::recorder,  ActionIds::recorder,  Labels::recorder,  Group::partsPages },
            { Action::muteLead,    ActionIds::muteLead,    Labels::muteLead,    Group::transport },
            { Action::muteBacking, ActionIds::muteBacking, Labels::muteBacking, Group::transport },
        };
        return table;
    }

    juce::KeyPress defaultKeyFor (TriggerAction action)
    {
        switch (action)
        {
            case TriggerAction::var1:         return juce::KeyPress (juce::KeyPress::F1Key);
            case TriggerAction::var2:         return juce::KeyPress (juce::KeyPress::F2Key);
            case TriggerAction::var3:         return juce::KeyPress (juce::KeyPress::F3Key);
            case TriggerAction::var4:         return juce::KeyPress (juce::KeyPress::F4Key);
            case TriggerAction::fill1:        return juce::KeyPress (fillOneKey);
            case TriggerAction::fill2:        return juce::KeyPress (fillTwoKey);
            case TriggerAction::fill3:        return juce::KeyPress (fillThreeKey);
            case TriggerAction::fill4:        return juce::KeyPress (fillFourKey);
            case TriggerAction::breakSection: return juce::KeyPress (breakKey);
            case TriggerAction::intro1:       return juce::KeyPress (introOneKey);
            case TriggerAction::intro2:       return juce::KeyPress (introTwoKey);
            case TriggerAction::intro3:       return juce::KeyPress (introThreeKey);
            case TriggerAction::end1:         return juce::KeyPress (endOneKey);
            case TriggerAction::end2:         return juce::KeyPress (endTwoKey);
            case TriggerAction::end3:         return juce::KeyPress (endThreeKey);
            case TriggerAction::startStop:    return juce::KeyPress (juce::KeyPress::spaceKey);
            default:                          return {};
        }
    }

    size_t indexOf (TriggerAction action) { return static_cast<size_t> (action); }

    bool isMidiNote (int note) { return juce::isPositiveAndBelow (note, TriggerBindings::midiNoteCount); }

    /** Key identity for bindings: the key and its modifiers (the typed character differs with Shift / layout). */
    bool sameKey (const juce::KeyPress& first, const juce::KeyPress& second)
    {
        return first.isValid() && second.isValid()
            && first.getKeyCode() == second.getKeyCode()
            && first.getModifiers().withoutMouseButtons() == second.getModifiers().withoutMouseButtons();
    }
}

namespace TriggerActions
{
    const std::vector<TriggerActionInfo>& all() { return actionTable(); }

    const TriggerActionInfo& info (TriggerAction action) { return actionTable()[indexOf (action)]; }

    std::optional<TriggerAction> fromId (const juce::String& id)
    {
        for (const auto& entry : actionTable())
            if (entry.id == id)
                return entry.action;
        return {};
    }

    std::optional<VoicePart> voicePartToMute (TriggerAction action)
    {
        if (action == TriggerAction::muteLead)
            return VoicePart::lead;
        if (action == TriggerAction::muteBacking)
            return VoicePart::backing;
        return {};
    }
}

TriggerBindings::TriggerBindings()
{
    pianoNotes.fill (noNote);
    resetPcToDefaults();
}

juce::KeyPress TriggerBindings::pcKey (TriggerAction action) const { return pcKeys[indexOf (action)]; }
int TriggerBindings::pianoNote (TriggerAction action) const        { return pianoNotes[indexOf (action)]; }

std::optional<TriggerAction> TriggerBindings::actionForKey (const juce::KeyPress& key) const
{
    for (const auto& entry : actionTable())
        if (sameKey (pcKeys[indexOf (entry.action)], key))
            return entry.action;
    return {};
}

std::optional<TriggerAction> TriggerBindings::actionForNote (int note) const
{
    if (! isMidiNote (note))
        return {};
    for (const auto& entry : actionTable())
        if (pianoNotes[indexOf (entry.action)] == note)
            return entry.action;
    return {};
}

std::optional<TriggerAction> TriggerBindings::bindKey (TriggerAction action, const juce::KeyPress& key)
{
    auto holder = actionForKey (key);
    if (holder == action)
        return {};
    if (holder.has_value())
        clearKey (*holder);
    pcKeys[indexOf (action)] = key;
    return holder;
}

std::optional<TriggerAction> TriggerBindings::bindNote (TriggerAction action, int note)
{
    if (! isMidiNote (note))
        return {};
    auto holder = actionForNote (note);
    if (holder == action)
        return {};
    if (holder.has_value())
        clearNote (*holder);
    pianoNotes[indexOf (action)] = note;
    return holder;
}

void TriggerBindings::clearKey (TriggerAction action)  { pcKeys[indexOf (action)] = {}; }
void TriggerBindings::clearNote (TriggerAction action) { pianoNotes[indexOf (action)] = noNote; }

void TriggerBindings::resetPcToDefaults()
{
    for (const auto& entry : actionTable())
        pcKeys[indexOf (entry.action)] = defaultKeyFor (entry.action);
}

void TriggerBindings::clearPiano() { pianoNotes.fill (noNote); }

TriggerBindings::NoteTable TriggerBindings::noteTable() const
{
    NoteTable table;
    table.fill (noAction);
    for (const auto& entry : actionTable())
    {
        const int note = pianoNotes[indexOf (entry.action)];
        if (isMidiNote (note))
            table[static_cast<size_t> (note)] = static_cast<int> (entry.action);
    }
    return table;
}

void TriggerBindings::savePc (juce::PropertySet& store) const
{
    for (const auto& entry : actionTable())
    {
        const auto& key = pcKeys[indexOf (entry.action)];
        store.setValue (pcKeyPrefix + entry.id, key.isValid() ? key.getTextDescription() : juce::String());
    }
}

void TriggerBindings::loadPc (const juce::PropertySet& store)
{
    for (const auto& entry : actionTable())
    {
        const auto settingsKey = pcKeyPrefix + entry.id;
        if (! store.containsKey (settingsKey))
            pcKeys[indexOf (entry.action)] = defaultKeyFor (entry.action);
        else
        {
            const auto description = store.getValue (settingsKey);
            pcKeys[indexOf (entry.action)] = description.isEmpty() ? juce::KeyPress() : juce::KeyPress::createFromDescription (description);
        }
    }
}

void TriggerBindings::savePiano (juce::PropertySet& store, const juce::String& keyboard) const
{
    for (const auto& entry : actionTable())
    {
        const auto settingsKey = pianoKeyPrefix + keyboard + keySeparator + entry.id;
        const int note = pianoNotes[indexOf (entry.action)];
        if (isMidiNote (note))
            store.setValue (settingsKey, note);
        else
            store.removeValue (settingsKey);
    }
}

void TriggerBindings::loadPiano (const juce::PropertySet& store, const juce::String& keyboard)
{
    for (const auto& entry : actionTable())
    {
        const int note = store.getIntValue (pianoKeyPrefix + keyboard + keySeparator + entry.id, noNote);
        pianoNotes[indexOf (entry.action)] = isMidiNote (note) ? note : noNote;
    }
}

juce::String TriggerBindings::deviceKey (const juce::String& vendorId, const juce::String& productId)
{
    return vendorId + deviceSeparator + productId;
}
