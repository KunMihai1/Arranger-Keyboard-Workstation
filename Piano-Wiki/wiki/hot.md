---
type: meta
title: "Hot Cache"
updated: 2026-12-11T23:30:00
tags:
  - meta
  - hot
status: evergreen
---

# Recent Context

## Last Updated
2026-12-11. **Voice track built on `feat/voice-track`, uncommitted** (owner approves the commit): LEAD / BACKING vocals
beside a song's MIDI play locked to classic playback, pitch kept (Signalsmith Stretch, `modules/signalsmith_stretch/`),
per-style tempo mode Fixed / Song ([[ADR-004 Song Timing Fixed Or Song]]), MUTE triggers. Waiting on the owner: the
VOICE strips board (`specs/assets/2026-12-11-voice-track/`), the manual test plan, commit approval. yt2midi lives in
WSL `~/yt2midi`; its evaluations run long and get killed under memory pressure: check free memory before a full build,
`/m:2 /p:CL_MPCount=2`. Detail in [[log]].

## Working rules (from `AGENTS.md`)
Spec → failing test → code. Root cause and a measurement before any fix; only proven problems;
minimal diff. **No AI attribution** in commits or PRs; no secrets, local files stay git-ignored, never read the
owner's env. UI redesign: commit / push / PR / merge without asking (owner, 2026-11-24); other work asks first.
Before finishing: Opus reviewer, then verify each of its claims yourself.

## Key Facts
- JUCE 8.0.13 **sample-based** arranger keyboard (SFZ, no oscillators). [[Keyboard & Main UI]]
  (`MainComponent`) wires everything; [[Arranger Engine]] and [[Track Playback]] run on
  `HighResolutionTimer` threads, not the message thread.
- **No file over 800 lines** (CI). Big classes span several `.cpp`s. [[ADR-003 800-Line File Cap Split By Responsibility]].
- **`NoteLayer` draws on the GL render thread without the message lock**. [[GL Overlay Rendering]].
- The audio callback now also renders the voice track ([[Audio & SFZ Playback]]): no allocation / lock / I/O there;
  `VoiceStretcher.cpp` is compiled `/O2` even in Debug (`Directory.Build.targets`, `skipPCH`).
- Tests live in `ci/Tests.jucer`; exit code = failures, also check the `TOTAL` line. A failed debug assert opens a
  modal dialog on the owner's screen: run the exe with a watchdog, stop only your own PID.
  Current: **unit 6878, arranger 770, integration 130 (+7 skipped), display 14**. Screen: 125 %.

## Build / Test
- App `Builds\VisualStudio2022\Arranger Workstation.sln`, Debug x64; close the app first (PDB lock).
- Projucer detaches: `Start-Process -Wait`; quote `"Arranger Workstation.jucer"` (space in name).
- Header layout change → `/t:Rebuild`. New `Source/` file → add to **both** `.jucer`s (Python, keep CRLF).
- The test exe writes `test-results.txt` to its working directory: use `Start-Process -WorkingDirectory`.
- CI caches compiled JUCE objects (key hashes `ci/JuceLibraryCode` and `Directory.Build.*`: the voice change
  rebuilds it cold once).

## Active Threads / Next
Full task list with states: [[Owner Backlog]].
- 🟡 **Voice track** §1c: board review → build the strips (fader, MUTE, Choose…, FIXED | SONG); manual test plan
  `docs/superpowers/test-plans/2026-12-11-voice-track.md`; the Controls page Transport column now has 10 rows (tight).
- 🟡 **UI redesign**: every page done; the agent checks the running app 1:1 against the boards before finishing.
- ✅ Drum kit SFZ (#101), track playback expression (#102), red missing SFZ (#103), assignable triggers.
- ⬜ Device changes while playing (needs a second device). 🟡 Phase 7a manual sign-off 0/9 (owner).
- Open, owner's call: the drum kit menu shows a missing kit plainly; a moved MIDI track file is dropped on load.
