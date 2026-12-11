---
type: flow
title: "Assignable Triggers Flow"
created: 2026-12-01
updated: 2026-12-11
tags:
  - flow
  - controls
  - midi
  - ui
status: active
related:
  - "[[Keyboard & Main UI]]"
  - "[[MIDI Handling]]"
  - "[[Section Switch Flow]]"
---

# Flow: a PC key or piano key fires a panel action

Owner's idea (2026-11-23), built 2026-12-01 (`feat/assignable-triggers`). Every panel button (32 actions: Intro 1-3,
Var 1-4, Fill 1-4, Break, End 1-3, Start / Stop, Start, Stop, Sync Start, Auto Fill, Rec, Tempo -/+, Part left /
right, the seven pages) can be fired by a **PC key** and / or a **piano key**. Assigned on Settings › **Controls**
(board `StageControls`).

```
PC key ─► MainComponent::keyPressed (after Esc, before Z/X octave) ─► TriggerController::keyPressed
            │  only while the panel shows and no StageAlert; never while a TextEditor has focus;
            │  once per press (TriggerKeyRouter; keyStateChanged forgets released keys)
            ▼
          StagePanel::trigger (action) ─► the named panel button's onClick  (same path as a click)
            ▲                               Tempo -/+: one step, one gesture · Start/Stop: Start LED decides
            │
piano key ─► MidiHandler::handleIncomingMidiMessage (MIDI thread, midiMutex held)
             takeTriggerNote: learn callback first, then the 128-note atomic table
             bound note-on → onTriggerNote → callAsync → TriggerController::pianoTrigger
             (the note never sounds, reaches no listener / synth / MIDI out / chord recognition; note-off passes)
```

## Pieces
- `Common/TriggerBindings` — pure model: actions (id persisted, label, group), PC key + piano note per action,
  move-on-conflict, defaults, save / load. **Defaults:** F1-F4 Var · 1-4 Fill · 5 Break · C V B Intro · N M , End ·
  Space Start/Stop. None is a PC note key (A W S E D F T G Y H U J K O L P ; ') or **Z / X (octave down / up)**.
- `Common/TriggerKeyRouter`, `Common/TriggerController` — when a key / note may fire; hands the open keyboard's notes
  to the MIDI gate; saves. `KeyboardListener::isTriggerKey` — a bound key plays no note.
- `UI/Stage/ControlsView` — the Controls view (learn: click a box, press / play; Esc cancels; right-click clears;
  Reset asks first). `StagePageFrame::setLeadingActions` puts General | Controls after the page title.
- `UI/MainComponentTriggers.cpp` — the glue (no logic of its own).

## Storage (settings file)
- PC keys, global: `Trigger.Pc.<id>` = `KeyPress::getTextDescription()`; empty = cleared on purpose; missing = default.
- Piano keys, per keyboard: `Trigger.Piano.<VID>_<PID>.<id>` = note; loaded when Play opens the MIDI input. With the PC
  keyboard as input no note is a trigger (the piano boxes are dimmed).

## Voice track MUTEs (2026-12-11, `feat/voice-track`)
`muteLead` / `muteBacking` (labels "Mute lead" / "Mute backing", Transport column, no default key) are **appended
last** to `TriggerAction` (`TriggerActions::lastAction`): piano notes are saved by action index, so no older index
moves. They have no panel button: `MainComponent::triggersInit`'s `fire` sends them to `toggleVoiceMute` (via
`TriggerActions::voicePartToMute`), which toggles the open style's part, saves it with the style and says "Lead voice
muted" / "… on" on the panel screen. The Transport column now has 10 rows; its last keycap ends 1.5 px above the hint
row at scale 1 (tight; flagged for the owner's board review).

## Not the same thing
The per-style **playing range** start / end notes (Voices page) also start / stop playback silently
(`onStartNoteSetting` / `onEndNoteSetting`); they are unchanged. A trigger binding on the same note wins (checked first).

## Tests
`test_trigger_bindings`, `test_stage_panel_triggers`, `test_midi_trigger_notes`, `test_trigger_keys`,
`test_trigger_controller`, `test_controls_view`, `test_stage_page_frame` (leading actions). Live: 1:1 with the board,
learn / fire / clear / reset / restart. The piano half needs a hardware keyboard (owner).
