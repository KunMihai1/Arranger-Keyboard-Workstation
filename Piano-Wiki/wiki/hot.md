---
type: meta
title: "Hot Cache"
updated: 2026-12-01T23:50:00
tags:
  - meta
  - hot
status: evergreen
---

# Recent Context

## Last Updated
2026-12-01. **Real login confirmed** with the owner's account. Right-click glitch not reproducible.
SFZ switch fixed (#95). **Arranger "sounds different" with SFZ fixed**: every track plays on its strip's channel
(`fix/sfz-track-channels`, live-checked). **Assignable triggers** built (#96): PC / piano keys fire every panel
action, Settings › Controls; its launch assertion (static `juce::String` from UTF-8 bytes) fixed (#99). **Owner's SFZs:
`Downloads/SFZ FILES.zip`**. Owner (2026-11-27): continue without stopping;
agent commits / pushes / merges. Screen shared: screenshot first. `docs/superpowers/` is **local only**. Detail in [[log]].

## Working rules (from `AGENTS.md`)
Spec → failing test → code. Root cause and a measurement before any fix; only proven problems;
minimal diff. **No AI attribution** in commits or PRs; no secrets, local files stay git-ignored, never read the
owner's env. UI redesign: commit / push / PR / merge without asking (owner, 2026-11-24); other work asks first.
Before finishing: Sonnet reviewer, then verify each of its claims yourself.

## Key Facts
- JUCE 8.0.13 **sample-based** arranger keyboard (SFZ, no oscillators). [[Keyboard & Main UI]]
  (`MainComponent`) wires everything; [[Arranger Engine]] and [[Track Playback]] run on
  `HighResolutionTimer` threads, not the message thread.
- **No file over 800 lines** (CI). Big classes span several `.cpp`s (`MainComponentStage.cpp`, …).
  [[ADR-003 800-Line File Cap Split By Responsibility]].
- **`NoteLayer` draws on the GL render thread without the message lock**; motion in pure
  `NoteField`. Hiding it detaches the GL context. [[GL Overlay Rendering]].
- Tests live in `ci/Tests.jucer`; exit code = failures, also check the `TOTAL` line.
  Current: **unit 6448, arranger 770, integration 130 (+7 skipped), display 14**. Screen: 125 %.
- Visual checks: screenshot/click the app's window by process id ; boards: `specs/assets/…/render/render.sh`.

## Build / Test
- App `Builds\VisualStudio2022\Arranger Workstation.sln`, Debug x64; close the app first (PDB lock).
- Projucer detaches: `Start-Process -Wait`; quote `"Arranger Workstation.jucer"` (space in name).
- Header layout change → `/t:Rebuild`. New `Source/` file → add to **both** `.jucer`s.
- Git Bash `sed -i` drops CRLF in `.jucer` files — edit them with Python.
- Precompiled header + root `Directory.Build.*`: one-file rebuild ~2.6 s, clean ~30 s; editing
  `Source/PrecompiledHeader.h` needs a Projucer re-save. [[Dependencies Index]]
- CI caches compiled JUCE objects (filled by runs on `main`; key hashes `ci/JuceLibraryCode`).

## Active Threads / Next
Full task list with states: [[Owner Backlog]].
- 🟡 **UI redesign** (spec `docs/superpowers/specs/2026-11-23-ui-redesign-design.md` + part 2): every page done; owner:
  same look on every resolution, agent checks the running app **1:1** against the boards before finishing.
- ✅ **Assignable triggers** ([[Assignable Triggers Flow]]); owner to try the piano half on a hardware keyboard.
- 🟡 **Next:** SFZ library Assign / Import as a Voices sub-page (owner picked; reuses `InstrumentPicker`) — [[Owner Backlog]].
- ✅ Instrument presets: owner chose **Effects only** (2026-12-01); the unused `InstrumentHandler` table is deleted.
- ✅ Arranger "sounds different" with SFZ (strip channel = slot). ⬜ Device changes while playing (needs a second device).
- Ponytail skills installed user-wide (owner: "use ponytail for anything"); repo rules win where they differ.
- 🟡 Phase 7a manual sign-off 0/9 — the owner does it.
- Local `Builds/` can lag new `.cpp`s (link errors): Projucer re-save first.
