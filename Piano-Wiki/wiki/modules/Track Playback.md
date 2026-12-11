---
type: module
title: "Track Playback"
path: "Source/Playback/ (TrackPlayer, Track, TrackListComponent, TrackEntry, MidiNotesTableModel)"
status: active
language: cpp
purpose: "Classic multi-track MIDI sequencing, playback and per-track UI"
depends_on:
  - "[[MIDI Handling]]"
used_by:
  - "[[Keyboard & Main UI]]"
  - "[[Arranger Engine]]"
created: 2026-06-06
updated: 2026-12-11
tags:
  - module
  - playback
related:
  - "[[Arranger Engine]]"
sources: []
---

# Track Playback

## Purpose
The original ("classic") playback engine: plays multiple MIDI tracks together with per-track volume, instrument and channel, BPM/time-signature changes during playback, and the UI to manage tracks.

## Key files
- `TrackPlayer.h/.cpp` — `MultipleTrackPlayer`: `juce::HighResolutionTimer` + `TrackListener` + `Subject<TrackPlayerListener>`. Plays a vector of `TrackEntry`, each as a filtered `juce::MidiMessageSequence`. Live BPM change through `TempoClock` (below), time signature, per-channel volume/instrument, `onElapsedUpdate` (beats) and `onMidiMessage` (SFZ inject). Each track's notes keep the channel its sequence was built on (the strip's channel, set in `CurrentStyleComponent::applyBPMchangeBeforePlayback`); `syncPlaybackSettings` sends program / CC7 on that channel too. Until 2026-12-01 it renumbered filled melodic tracks 2, 3, … (see [[Audio & SFZ Playback]]).
- `Track.h/.cpp` — `Track`: a UI `juce::Component` for one track (volume slider, instrument chooser, name, channel, type), serializable to/from JSON. Its channel follows its slot (`setTypeOfTrack`): melodic = 1 + slot number (slot 1 → 2 … slot 8 → 9), percussion = 10; the channel is not saved. Acts as `Subject<TrackListener>`; supports copy/paste/rename/delete and note-info display.
- `TrackListComponent.h/.cpp` (+ `TrackListComponentFolders.cpp`, `TrackListComponentPage.cpp`) — the track library
  (folders → tracks, MIDI import, rename / remove dialogs — in-app `StageDialog`s since 2026-11-25: a
  `juce::AlertWindow` cost 0.5–1 s per open in Debug, almost all in its balanced-line text layout; import / error
  messages go to the stage screen through `onInfo`), shown as the Style page's **track picker** (board
  `PageTracks`): LCD rows with glyphs, details column, Open folder / Use in slot N (= double-click), SORT stepping the
  hidden sort combo. Picking returns to the style through `callAsync` (never deletes the picker inside its own click).
- `Track.h/.cpp` — one style slot drawn as a track strip (name on an LCD strip, instrument button, `StageFader`,
  Notes). `MidiNotesTableModel` + `TableContainer` (`CustomTableContainer*.cpp`) — the **notes page** (board
  `PageNotes`): # column, velocity bars, Whole track / Back to recorded buttons that set the old choice and run the
  old action; Cancel in their confirm dialog is a dismissal (`TableDialog::resultIdFor`).
- `MidiNotesTableModel.h/.cpp` — table model showing the notes of a track.
- Saved in `myTracks.json` by `TrackIOHelper` (`Source/Common/IOHelper.cpp`): folders, each track with its own
  MIDI `filePath` + `trackIndex` (since 2026-11-27; older saves only had the folder's first file, which is still the
  fallback). Each file is read once per load; a track whose file is gone is skipped, its folder stays.
- Supporting headers: `TrackEntry.h` (track data + `MidiMessageSequence`), `TrackListener.h`, `TrackPlayerListener.h`, `StyleSection.h`.

## How it works
`MultipleTrackPlayer` holds filtered MIDI sequences and steps each track's `nextEventIndex` on a high-res timer, emitting to MIDI-out and `onMidiMessage`. The sequences are scaled for the tempo at Start; `TempoClock` (`Source/Playback/TempoClock.h`) advances the
position in their own seconds by wall-clock time x live tempo / that tempo, so a tempo change while playing keeps the
musical position and changes the speed (beats = position x start tempo / 60). Nothing is rescaled while playing; the
old `applyBPMchangeDuringPlayback` (rescaled on the message thread while the timer read, kept the position in seconds,
never called) is gone (2026-11-28). The `Track` components provide the editing UI and notify the player of volume/instrument changes via the listener/subject pattern.

## Connects to
- Depends on: [[MIDI Handling]] (shared MIDI-out, channels).
- Used by: [[Keyboard & Main UI]]; [[Arranger Engine]] consumes the same `TrackEntry` data (`ArrangerPatternBuilder` builds sections from tracks). The arranger is a **parallel** engine — the classic player is left intact.

## Notes / gotchas
- **Posted callbacks carry a liveness token** (2026-11-24, fixes the open-style delete crash): `MultipleTrackPlayer` owns a
  `std::shared_ptr<bool> liveness`; every `callAsync` lambda holds a weak copy and returns if it expired, so a stop
  posted just before destruction no longer runs in freed memory (test `CallbackLifetime`).
> [!key-insight] What the player sends, and the strip's settings (2026-12-02, `fix/track-playback-expression`)
> `TrackPlayback::playableEvents` (pure, `TrackPlayer.h`) keeps every **channel** message of a track's sequence
> (notes, pitch bends, CC11 expression, CC64 sustain, other CCs, aftertouch) except **program changes and CC7**, which
> the strip owns (its instrument and fader), and drops meta / sysex. Before, it kept only note on/off, so a song's
> slides, vibrato and dynamics never played (a yt2midi vocal line: ~8,600 bends, ~3,200 CC11 dropped).
> `updatePlaybackSettings` / `syncPlaybackSettings` send through `send()`: MIDI out **and** `onMidiMessage` (the SFZ
> engine). Before, only MIDI out, so with the SFZ engine a fader did nothing ("volume at 0, I still hear everything").
> `stop()` puts the tracks' channels back to rest (bend centre, CC64 off, CC11 full), never the hands' 1 / 16 (the
> Effects page owns their expression). Known consequence: a file's own effect CCs (CC91 reverb, CC10 pan, CC93 …)
> now reach its track channel's `ChannelDSP` and stay there after Stop.

> [!key-insight] Song timing and the song clock (2026-12-11, `feat/voice-track`, [[ADR-004 Song Timing Fixed Or Song]])
> A style plays its song **Fixed** (the straight grid, exactly as before) or **Song** (the recording's own timing from
> the MIDI's tempo map). `SongTempoMap` (pure: beats ↔ recording seconds from every track's tempo events, 120 BPM
> without, bar-smoothed variant) and `SongTimeline` (pure: `readingAt(clockBeats, liveTempo)` → song seconds / beat /
> rate; `moveToSongTimeline`) live in `Source/Playback/`. The song = the first filled strip's MIDI file; `StyleVoice`
> (`Source/Styles/`) holds the open style's mode, tempo map and voice parts, glued in
> `CurrentStyleComponentVoice.cpp`. At classic Start (`prepareSongTiming`) Song mode moves the **copies** handed to the
> player onto the song timeline (the library entry and the notes page keep the grid); the player gets the timeline,
> reports `reading.beat` to the beat bar (Fixed: = `clock.beats()`, unchanged) and publishes song seconds, wall time
> and rate to the shared `SongClockShare` (seqlock, `std::atomic_load` of the `shared_ptr`) on Start, every tick,
> Stop and its destructor (a style removed mid-play) — the voice track reads it on the audio thread ([[Audio & SFZ Playback]]). A style with no `tempoMode` key is
> automatic: Song once its song has a voice (tempo set to the song's average, whole BPM), else Fixed. A new song
> while playing keeps the playing speed; the next Start takes its tempo. Emptied strips leave the tempo alone.

> [!key-insight] Two engines coexist
> `MultipleTrackPlayer` (classic) and `ArrangerEngine` (new) are independent. Output is re-routed when switching engines — see commit history on `arranger-engine-phase1`.
