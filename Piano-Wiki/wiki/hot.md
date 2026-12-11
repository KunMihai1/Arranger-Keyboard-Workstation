---
type: meta
title: "Hot Cache"
updated: 2026-12-11T12:00:00
tags:
  - meta
  - hot
status: evergreen
---

# Recent Context

## Last Updated
2026-12-11. Missing / moved SFZ library file shows in **red** (`sfzRowInk`): merged, PR #103. Open, owner's call: the
drum strip's kit menu shows a missing kit plainly; a moved MIDI track file is dropped on load. Reviewer rule: **Opus**.
yt2midi lives in WSL `~/yt2midi` (not this repo; eval set `uv run yt2midi-eval`). Static `juce::String` from UTF-8
bytes asserts at launch (#99): keep `const char*` + `fromUTF8`. Screen shared: screenshot first. `docs/superpowers/`
is **local only**. Detail in [[log]].

## Working rules (from `AGENTS.md`)
Spec → failing test → code. Root cause and a measurement before any fix; only proven problems;
minimal diff. **No AI attribution** in commits or PRs; no secrets, local files stay git-ignored, never read the
owner's env. UI redesign: commit / push / PR / merge without asking (owner, 2026-11-24); other work asks first.
Before finishing: Opus reviewer (owner, 2026-12-04), then verify each of its claims yourself.

## Key Facts
- JUCE 8.0.13 **sample-based** arranger keyboard (SFZ, no oscillators). [[Keyboard & Main UI]]
  (`MainComponent`) wires everything; [[Arranger Engine]] and [[Track Playback]] run on
  `HighResolutionTimer` threads, not the message thread.
- **No file over 800 lines** (CI). Big classes span several `.cpp`s (`MainComponentStage.cpp`, …).
  [[ADR-003 800-Line File Cap Split By Responsibility]].
- **`NoteLayer` draws on the GL render thread without the message lock**; motion in pure
  `NoteField`. Hiding it detaches the GL context. [[GL Overlay Rendering]].
- Tests live in `ci/Tests.jucer`; exit code = failures, also check the `TOTAL` line.
  Current: **unit 6542, arranger 770, integration 130 (+7 skipped), display 14**. Screen: 125 %.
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
- ✅ Drum kit SFZ (#101), track playback expression (#102), red missing SFZ (#103).
- ⬜ Voice track: [[Owner Backlog]] §1c.
- ✅ Assignable triggers (owner to try on a hardware keyboard); SFZ Assign / Import sub-pages; arranger channels.
- ⬜ Device changes while playing (needs a second device).
- Ponytail skills installed user-wide (owner: "use ponytail for anything"); repo rules win where they differ.
- 🟡 Phase 7a manual sign-off 0/9 — the owner does it.
- Local `Builds/` can lag new `.cpp`s (link errors): Projucer re-save first.
