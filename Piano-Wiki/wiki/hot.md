---
type: meta
title: "Hot Cache"
updated: 2026-12-02T03:10:00
tags:
  - meta
  - hot
status: evergreen
---

# Recent Context

## Last Updated
2026-12-02. Drum kit: PR #101. Track playback fix (`fix/track-playback-expression`, stacked, uncommitted): bends /
CC11 / CC64 now play, the fader reaches the SFZ engine, moved SFZ files show "(file missing)". Owner's SFZs:
`OneDrive/Desktop/SFZ/SFZ FILES`. Static `juce::String`
from UTF-8 bytes asserts at launch (#99): keep `const char*` + `fromUTF8`. Screen shared: screenshot first.
`docs/superpowers/` is **local only**. Detail in [[log]].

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
  Current: **unit 6536, arranger 770, integration 130 (+7 skipped), display 14**. Screen: 125 %.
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
- 🟡 **Drum kit SFZ** PR #101 (manual plan `docs/superpowers/test-plans/2026-12-02-drum-kit-sfz.md`).
- 🟡 Track playback fix: reviewed, awaits owner's OK to commit. ⬜ Voice track: [[Owner Backlog]] §1c.
- ✅ Assignable triggers (owner to try on a hardware keyboard); SFZ Assign / Import sub-pages; arranger channels.
- ⬜ Device changes while playing (needs a second device).
- Ponytail skills installed user-wide (owner: "use ponytail for anything"); repo rules win where they differ.
- 🟡 Phase 7a manual sign-off 0/9 — the owner does it.
- Local `Builds/` can lag new `.cpp`s (link errors): Projucer re-save first.
