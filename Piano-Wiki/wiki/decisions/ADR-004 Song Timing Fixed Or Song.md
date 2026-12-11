---
type: decision
title: "ADR-004: Song Timing, a Per-Style Fixed / Song Tempo Mode Shared With the Voice Track"
status: active
date: 2026-12-11
context: "The voice track (Owner Backlog §1c) must stay locked to classic MIDI playback, but the app played every MIDI file on a straight grid at one tempo while yt2midi songs carry a tempo on every beat"
created: 2026-12-11
updated: 2026-12-11
tags:
  - decision
  - playback
  - audio
related:
  - "[[Track Playback]]"
  - "[[Audio & SFZ Playback]]"
  - "[[ADR-001 Pure Schedulers and Parallel Engine]]"
---

# ADR-004: Song Timing — Fixed / Song, One Timeline for MIDI and Voice

## Context
Classic playback took only a file's **first** tempo and played every event on a straight beat grid at the knob's
BPM. yt2midi writes a tempo on every beat so each MIDI beat lands on the recording's beat (tick 0 = audio sample 0).
Measured on 5 songs (spec `docs/superpowers/specs/2026-12-11-voice-track-design.md` §1.3): the best constant tempo is
up to **1.07 s** off the real timeline on the live songs (27 s on rubato classical). A voice played at a constant rate
cannot stay with the grid, and the grid is not the song's real timing.

## Decision
Owner (2026-12-11): **both, as a per-style setting "Tempo: Fixed / Song"**, saved as `tempoMode` in
`allStyles.json`. A style without the key is *automatic*: Song when its song has a voice, Fixed (= before) otherwise;
it settles into an explicit Song the first time a voice is found.
- **Fixed:** the MIDI plays exactly as before (unit test: identical sequences). The voice follows the grid through
  the song's tempo map, **bar-smoothed** (yt2midi's beats are snapped to 20 ms, ±5 % beat to beat; per bar they are
  steady), time-stretched with the pitch kept.
- **Song:** at Start the copies handed to the player move onto the song's own timeline:
  `time' = M.secondsAt(gridTime × start / 60) × reference / start`; one rate `live / reference` scales MIDI and voice.
  `reference` = the song's average tempo on the knob's 1 BPM step, shown on the knob; at it the voice plays unprocessed.
- One clock: the player publishes `songSeconds`, wall time and rate to `SongClockShare` (seqlock over atomics) on every
  tick; the audio thread's `VoiceTrack` reads it. The song is the first filled strip's MIDI file; its tempo map times
  every strip.

## Consequences
- A yt2midi song in Song mode plays its real groove instead of the grid — audible, intended.
- Pure, unit-tested pieces: `SongTempoMap`, `SongTimeline`, `StyleVoice` (respects [[ADR-001 Pure Schedulers and Parallel Engine]]:
  no I/O in the timing code; the tempo map is read on the message thread when the song changes).
- `TempoClock` stays as it was (one getter added); the beat bar shows the song's beat (Song: the recording's beats).
- The library entry keeps the grid sequence, so the notes page and its edits are unchanged.
- Arranger mode and external MIDI: no voice in v1 (the arranger loops sections; external MIDI has no audio callback).

## Alternatives rejected
Only Song (owner wanted the straight-grid option); only Fixed (voice warped on every beat, live songs drift); a
per-strip tempo map (strips of one song share one map; different maps would need one clock per strip).
