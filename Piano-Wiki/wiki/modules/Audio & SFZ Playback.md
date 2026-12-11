---
type: module
title: "Audio & SFZ Playback"
path: "Source/Audio/ (AudioHandler, SFZlibrary, SFZLibraryUI)"
status: active
language: cpp
purpose: "Renders MIDI to audio via per-channel SFZ synths with a DSP effects chain"
depends_on:
  - "[[MIDI Handling]]"
used_by:
  - "[[Keyboard & Main UI]]"
created: 2026-06-06
updated: 2026-12-11
tags:
  - module
  - audio
  - sfz
related:
  - "[[MIDI Handling]]"
sources: []
---

# Audio & SFZ Playback

## Purpose
Turns MIDI into sound. Hosts 16 SFZ synths (one per MIDI channel), applies a per-channel DSP effects chain, and manages the library of SFZ instruments and their assignment to styles.

## Key files
- `AudioHandler.h/.cpp` — `juce::AudioIODeviceCallback`. Owns `sfzero::Synth sfzSynths[16]` (one per channel), renders the audio block, and applies a `ChannelDSP` per channel. `loadSfz(file, channel)` loads instruments asynchronously (`pendingLoads`, `onSfzLoadStart/Complete`, `onNoSfzForChannels`). Takes a `MidiHandler&` to pull MIDI.
- `ChannelDSP` (struct in `AudioHandler.h`) — per-channel effects: state-variable filter (CC74 cutoff / CC71 resonance), `juce::Reverb`, `BbdChorus` (CC93), tremolo, delay line (L/R, `FractionalDelayLine`), distortion (tanh drive), random mod, expression. Caches derived values (e.g. tremolo phase increment, distortion norm factor).
- `SFZlibrary.h/.cpp` — `SFZLibraryManager`: persistent library of `SFZLibraryEntry` (id, name, path) plus `SFZStyleMappings` (style id → {instrument number → entry id}). Add/remove files, assign SFZ to a style+instrument, import mappings between styles, resolve `getSfzForStyleInstrument()`. Also owns the shared GM name table — `getGMInstrumentNames()` / `getGMInstrumentName(int)` (free functions, since instrument numbers are the keys mappings are stored under).
- `SFZLibraryUI.h/.cpp` — UI for managing the SFZ library and assignments. `buildInstrumentList()` just points at `getGMInstrumentNames()`. Since 2026-11-26 it is the Voices page's SFZ library column (it was a panel on the Settings page): an LCD list, file name left and what it plays in the open style right (`sfzAssignmentText`: the GM name, or "N instruments"); Load SFZ… / Assign to style track… / Import mappings…; right-click a row → Remove. Always enabled (loading still needs the internal engine). Since 2026-12-01 Assign and Import open a **sub-page of the Voices page** (no call-outs): Assign = the Style page's `InstrumentPicker`, marked on the lowest program the SFZ plays in the open style; Import = `SfzStylePicker` (LCD list of the other styles with mappings, by name). `SFZLibraryUI` owns the sub-page (`getSubPage`, `closeSubPage`, `onSubPageChanged`); `MainComponent::voicesSubPageChanged` swaps it for the columns and the title; Exit / Esc close it first; a pick closes it via `callAsync` (not inside its own click). Results and reasons go to the panel screen (`onMessage` → `showStageMessage`), not `StageAlert`. The old `InstrumentChooserComponent` is deleted.

## How it works
The audio device drives `AudioHandler`'s callback. It pulls MIDI (live keyboard, [[Arranger Engine]] / [[Track Playback]] inject via `onMidiMessage`, or [[MIDI Handling]]'s record player), feeds each channel's `sfzero::Synth`, then runs that channel's `ChannelDSP` chain before mixing to output. Which SFZ loads on which channel is resolved through `SFZLibraryManager` style/instrument mappings.

## Connects to
- Depends on: [[MIDI Handling]] (`MidiHandler&`, channel routing).
- Used by: [[Keyboard & Main UI]] (`MainComponent` owns `AudioHandler` + `SFZLibraryUI`); inject callbacks from [[Arranger Engine]] and [[Track Playback]].

## Notes / gotchas
> [!key-insight] 16 channels, 16 synths
> One `sfzero::Synth` and one `ChannelDSP` per MIDI channel (index 0–15). CC74/CC71 map to the filter; neutral values (127 cutoff / 0 resonance) mean no filtering.

> [!key-insight] Async loads
> SFZ loading is asynchronous and tracked with atomics; UI reacts via the `onSfzLoad*` callbacks. SFZero lives under `modules/SFZero/`.

> [!key-insight] SFZs are mapped per style + instrument — channels are only routing
> Nothing in `SFZLibraryManager` stores a channel: the map is `styleId → {instrumentNumber → entryId}`. Channels appear one layer down, where `MainComponent::loadSfzForCurrentStyle` resolves a file and routes it — **ch 1 = left hand, ch 16 = right hand, other channels = style tracks** (from `display->getTrackChannelInstruments()`). By the time `AudioHandler` has the file, the style/instrument identity is gone. Keep this in mind for anything user-facing: the user assigns by style + instrument and never sees a channel number.
>
> **Playback must use the same channel.** Each strip's SFZ loads on the strip's channel (1 + slot, drums 10; an empty strip clears its channel, the last strip on a channel wins), so classic play, the track player and the arranger (`CurrentStyleComponent::applyLiveTrackSettings`) all send a track on its strip's channel. Before 2026-12-01 they numbered filled tracks themselves, so a track after an empty strip played on a channel with no SFZ (silent) — the owner's "arranger sounds different with SFZ". External MIDI hid it (Start sends the program on whatever channel plays).

> [!key-insight] Channel 10 plays the style's drum kit (2026-12-02, `feat/drum-kit-sfz`)
> A percussion strip's instrument is −1 and the style map is keyed by GM program 0–127, so before this channel 10 got
> no file and `loadSfz` **cleared it**: with the SFZ engine drums were always silent (an external MIDI device hid it).
> `SFZLibraryData::styleDrumKits` (style id → entry id, JSON key `styleDrumKits`, absent in old files = none) and
> `SFZLibraryManager::getSfzForStrip(style, channel, instrument)` give channel 10 the kit; `loadSfzForCurrentStyle`
> uses it. Set from **Voices › SFZ library › Assign… › Drum kit (channel 10)** (`SfzAssignPage`, an `InstrumentPicker`
> subclass) or the **drum strip's button** (`Display::showDrumKitPicker`, an `SfzStylePicker` list with "No drum kit").
> The strip caption shows the kit (`MainComponent::refreshDrumKitCaption`, also with audio out closed). A kit plays the
> notes it maps: `Djembuka_Lap.sfz` uses its own layout (36 doum, 41 tek, 43 ka, 38 side, 39 roll), not GM.
> `SFZLibraryIOHelper` moved to `Source/Common/IOHelperSfzLibrary.cpp` (IOHelper.cpp was at 796 lines).

> [!key-insight] A moved SFZ file looks assigned but loads nothing (2026-12-02, `fix/track-playback-expression`)
> An entry keeps its absolute `sfzPath`; when the owner's library folder moved, the entry still showed as assigned
> while `loadSfz` found no file and cleared the channel, and the notice said "No SFZ loaded for …", which read as
> "nothing assigned". Now `SFZLibraryEntry::isFileMissing()` marks the row "(file missing)" (`sfzRowName`), and
> `describeSfzSlot` appends " - file not found: <file>" (`SFZLibraryManager::getMissingSfzForStrip`). Fix for the user:
> remove the entry and add the file again from its new folder. Since 2026-12-04 such a row is also written in red
> (`sfzRowInk` → `StageLcd::alertColour`: `lcdAlertInk` on the LCD, `lcdAlertLit` on a selected row).

> [!key-insight] `onNoSfzForChannels` ships a bitmask, not a list
> Detection happens on the **audio thread** (`audioDeviceIOCallbackWithContext`), where allocating is not allowed. So unmapped channels accumulate lock-free in a `std::atomic<int>` via `fetch_or(1 << ch)` (0-based bits), and the message thread claims the batch with `exchange(0)`. `MainComponent` unpacks the mask back into channel numbers.

> [!key-insight] `describeSfzSlot` reverses the routing for user-facing messages (2026-08-11, `b5765e9`)
> The missing-SFZ popup used to print the raw channel mask ("No SFZ loaded for channel: 16") — engine vocabulary the assign dialog never shows. `MainComponent::describeSfzSlot(channel)` now inverts the routing above and reports "Violin (right hand) in style Pop Ballad". It re-reads the **live** state that decided the routing (`midiHandler.getProgramNumberLeft/RightHand()` for ch 1/16, live track objects otherwise) rather than caching anything at load time, so it cannot go stale. **Caveat:** the load path reads ch1/16 program numbers from `propertiesFile` while `describeSfzSlot` reads `midiHandler` — two stores kept in one-way sync by `loadSettings` (`MainComponent.cpp:682`). Any future write to the properties key that bypasses `loadSettings` would make the popup name a stale instrument.

## The `ChannelDSP` chain (mapped 2026-08-29)

`process()` is a **serial, in-place chain**, not a selection. Every block, each stage whose parameter
is off-neutral processes `tempBuffer`; order is fixed and audible:

```
sfzero output → filter (CC74/71) → distortion (CC80) → chorus (CC93) → reverb (CC91)
              → tremolo (CC92) → delay (CC94) → randomMod (CC95) → expression (CC11)
              → gain + constant-power pan → mainBuffer
```

> [!key-insight] Which effects are hand-written vs JUCE's
> **Hand-written, per-sample:** tanh waveshaper distortion with gain compensation (`1/tanh(drive)`
> cached as `distortionNormFactor`), tremolo (5 Hz LFO, manual phase accumulator), delay
> (`FractionalDelayLine`, Lagrange-3, *not* `juce::dsp::DelayLine`), chorus (`BbdChorus`, a
> bucket-brigade model), random mod (one-pole smoothed noise). The delay line and the chorus are ports from
> the owner's `va-effects` repo. **JUCE's, configured and CC-mapped:** `StateVariableTPTFilter`,
> `juce::Reverb`. Useful to know before describing this work anywhere.

> [!key-insight] `> 0.005f` is a neutral-value bypass, not a CC check
> Params are `value / 127.0f`, so the smallest nonzero CC gives ≈0.0079 — the threshold sits just
> under it, cleanly separating CC 0 (skip) from CC 1 (process). Tightest margin is reverb
> (`norm * 0.85` → 0.0067); drop that factor below ~0.64 and CC 1 would silently fall under.
> The filter's check is different on purpose — `filterCutoffCC < 127 || filterResonanceCC > 0` —
> because its neutral is **127** (fully open), not 0. The rule: each bypass encodes what neutral
> means for *that* parameter.

> [!key-insight] Control rate vs audio rate
> `updateCC` (CC number → float, `switch (ccNumber)`) runs only when a MIDI CC arrives.
> `process` runs every block regardless and reads **state**, never events — there is no CC message
> to inspect at that point. That split is why `process` tests floats instead of CC numbers.

> [!key-insight] Post-render effects → no per-voice filtering
> The chain operates on the **summed** audio of every voice on that channel, so there is no per-note
> filter envelope and no key tracking. This is exactly why `AudioHandler.cpp:118-121` documents
> CC76 (filterTrack) and CC73/75/72 (attack/decay/release) as no-ops: they are per-voice concepts
> that post-render DSP cannot reach. True per-voice filtering would mean going inside sfzero.

> [!done] The delay bypass freeze is fixed (2026-08-30, `fix/dsp-quality`)
> The **write** used to sit *inside* `if (delayMix > 0.005f)`, so with the delay off nothing was
> written and `delayWritePos` stopped advancing — re-enabling replayed whatever was in the buffer
> when it was switched off, a stale echo of old material at full mix. The write is now
> unconditional and only the read/mix is gated, on the reasoning that a delay line is a record of
> recent history and has to stay one whether or not anyone is listening. The `%` operations were
> replaced with compare-and-wrap in the same change, which pays for most of the cost of running
> the loop every block. Covered by `test_channel_dsp.cpp` ("bypassing does not freeze the line").

> [!key-insight] Every CC-driven parameter is smoothed per sample (2026-08-30)
> `updateCC` now sets a **target**; `process` walks each `SmoothedParam` toward it one sample at a
> time. Previously a CC was applied as a constant for the whole block, stepping the parameter up to
> 750 times a second — every step a waveform discontinuity. Measured on a modulated filter, that
> plants sidebands at carrier ± n·blockrate roughly 98 dB above where per-sample updating leaves
> them, and because the artifact frequencies track the *host's* block size, the same code sounds
> different at 64 and 128 samples. Time constants are per parameter (expression 8 ms, filter and
> drive 20 ms, mixes and depths 25 ms) — see the reasoning in `prepare()`.
>
> Two things this exposed that were not obvious:
> - **Cutoff is smoothed as `log2(Hz)`, not Hz.** A one-pole covering hertz proportionally to the
>   distance remaining crashes through the top octaves at ~1/(τ·ln2) ≈ 70 octaves/second on a large
>   move, then crawls. That is a lurch, not a sweep, and it registers as a discontinuity.
> - **The filter is crossfaded in, not switched in.** A bypassed filter holds no state, and a
>   two-pole TPT lowpass with zero integrator state returns ≈`a2·x` on its first sample — about
>   0.18 of the input at a 20 kHz cutoff. That click predates the smoothing work; smoothing
>   everything else is what made it audible.

> [!key-insight] The distortion is antialiased with first-order ADAA (2026-08-30)
> `tanh` applied pointwise generates harmonics without limit; the ones above Nyquist fold back to
> `|fs − n·f|`, which are not harmonics of anything and which *descend* as the played note rises.
> That is why heavy drive sounded metallic in the top octaves. `Adaa1Tanh` evaluates the average of
> the curve across each sample interval instead — a difference of `log(cosh)`, its antiderivative.
> Measured in `test_channel_dsp.cpp` on a 5 kHz tone at CC80 = 127: alias-to-signal improves from
> **−13.07 dB to −19.25 dB**, for roughly 20% more CPU in that stage.
>
> Oversampling does far better (−51.7 dB at 4×) but costs ~23×, and **sixteen of these run in
> parallel** — about 38% of a core for one stage in a chain that also runs filters, chorus, reverb,
> delay and a sampler. ADAA is ~1.9% for all sixteen. This is a budget decision, not a claim that
> ADAA is the better algorithm.

> [!done] The delay time glides (2026-11-28, `fix/delay-fractional-read`)
> CC94 used to move the read head at once (a click). The time is now a double that glides to the
> target at most half a sample per sample, read through `FractionalDelayLine` (Lagrange-3).

> [!key-insight] CC93 is a bucket-brigade chorus, not `juce::dsp::Chorus` (2026-11-28)
> `BbdChorus` models a BBD: delay = 256 stages / (2 x clock), so a longer delay means a slower clock and
> less treble. The reconstruction lowpass follows the sweep (min of 12 kHz and 0.45 x clock), a 2:1 / 1:2
> compander wraps the line, and the line adds -78 dB noise. Juno settings: 0.5 Hz, 5 ms +- 2 ms, the
> right side a quarter cycle on. Two CPU changes from `va-effects`: filter coefficients every 16
> samples, and the compander's powers as sqrt and a plain ratio. Measured (Release): 116 ns per stereo
> sample against 200 for the original; 16 parts with the chorus on use 8.9 % of one core. It is
> skipped while closed (`isActive()`), and re-opening resets it and keeps the output dry for 12 ms
> while the line fills, so opening does not click.

> [!key-insight] SFZ loads run on threads the handler owns (2026-11-28)
> `loadSfz` queues each load on `AudioHandler::sfzLoaders` (a `juce::ThreadPool`, one thread per core). The
> destructor drops the queued loads and waits for the running ones before any member goes, and the completion
> message checks a weak alive token. Before, detached `Thread::launch` loads wrote into a destroyed handler
> when the app closed mid-load (`test_sfz_load_lifetime` crashed the runner).

> [!key-insight] A replaced SFZ is freed by the message thread, never the audio thread (2026-12-01)
> An `sfzero::Sound` owns every sample of its instrument, and each voice playing it holds a reference. A switch used to
> `clearSounds()` straight away, so the samples were freed by whoever let go last: the audio thread when the old
> instrument's last voice ended (measured 7.5 ms Release / 16.5 ms Debug in a 10.7 ms block — a dropout), or the
> loader inside the synth lock the callback waits on (up to 2.9 ms). Now every old sound goes to `SoundRetirement`
> first; the 250 ms timer (`releaseRetiredSounds`) frees the ones only that list still holds. Worst callback in the
> same harness after: 0.82 ms. A per-channel lock (`sfzSwapLocks`) keeps the pool's parallel loads from swapping one
> channel at once (a sound retired twice would never be freed). Load times with the owner's SFZs: 13–205 ms Release, 0.23–2 s Debug.

> [!key-insight] The audio callback flushes denormals
> `AudioHandler::audioDeviceIOCallbackWithContext` holds a `juce::ScopedNoDenormals`; JUCE's device layer
> sets nothing. Without it, filters and level followers fed exact silence decay into denormals:
> the chorus alone went from 111 to 152 ns per stereo sample on silence.

> [!key-insight] Effects apply to BOTH engines, but different code does the work
> One knob fires both paths, gated on which output is open (`MainComponent.cpp:770-776`, and again
> in `sendEffectsBeforePlaying` `:902-916`): `MidiDevice::sendMidiCC` → external device (its own
> effects engine), `MidiHandler::injectCC` → `ChannelDSP` (yours). CC7/10/91/92/93 follow GM2 so
> both engines agree. **CC80 (distortion), CC94 (delay), CC95 (random mod) diverge** — GM2 reads
> 94 as celeste/detune and 95 as phaser, so those three knobs do something different, or nothing,
> on external gear. See [[MIDI Handling]].

> [!key-insight] The voice track: audio files locked to classic playback (2026-12-11, `feat/voice-track`)
> Two parts, LEAD and BACKING (`vocals_lead.wav` / `vocals_backing.wav` beside the song's MIDI, `VoiceFileLocator`),
> each a `VoiceTrack` owned by `AudioHandler`, rendered after the 16 channels. `AudioHandler::loadVoice`
> (`AudioHandlerVoice.cpp`) decodes the whole file at the device rate on `sfzLoaders` (`VoiceAudio::decode`, windowed
> sinc with its 100-sample latency removed; a request counter drops stale loads; a new device rate drops the old audio
> in `prepare` and reloads); the message thread hands it over through one
> atomic pointer and the replaced one comes back through a one-slot retirement the 250 ms timer frees
> (`releaseRetiredVoices`). Per block the track reads `SongClockShare` (written by the track player, see
> [[Track Playback]]; `tryRead`, a torn read keeps the last good one): a new Start generation → `outputSeek` to the
> clock, after a fade-out when the voice is heard (no click on a restart); otherwise `VoiceSync` nudges the rate
> (in sync ≤ 2 ms, up to ±5 % at 2 / s, seek past 80 ms) and `VoiceStretcher` (Signalsmith Stretch, MIT, vendored in
> `modules/signalsmith_stretch/`) plays at that rate with the pitch kept; gain = fader × MUTE through a 10 ms linear
> ramp, so Stop / MUTE never click. Harness (spec §6): 0 allocations in `outputSeek` / `process` / `reset` after one
> warm-up, ratio 1 nulls at −124 dB (always through the stretcher), latency 60 ms in + 90 ms out with
> `splitComputation`. Unoptimised Debug was 31 % of a 512 block with p99 over budget, so `VoiceStretcher.cpp` is
> compiled `/O2` without `/RTC1` in Debug (`Directory.Build.targets`, `skipPCH` in both `.jucer`s; no JUCE header in
> it): p99 0.58 ms per 512 block at 48 kHz. Arranger mode / external MIDI: no voice (v1). Memory ≈ 0.38 MB/s per part.
