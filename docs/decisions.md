# Decisions

Decisions made so far. The full plan will build on these.

## 1. Name and repositories (2026-12-12)

The plugin is called **Syd Drums**.

There are two repositories:

- `syd-drums-research` (private, never public): Clavia's firmware, updater, manual, factory banks, decompiled code and analysis notes. This is the reverse-engineering side.
- `syd-drums` (this repository; private now, public at release): only our own code, a functional spec and tests.

Rules for this repository:

- No firmware, decompiled code or Clavia files, and no tables copied from the firmware. Tables are generated from formulas fitted to the measured ones.
- No Clavia factory presets. Users can import their own `.nd2_bank` files.
- No "Nord" in the product name, UI or visual design.
- The history is audited before the repository goes public.

## 2. Clean-room process (2026-12-12)

The research produces a functional spec: parameters, ranges, curves, and the DSP algorithms described as math and prose. The plugin is written from that spec, not by translating decompiled code.

## 3. Reference for testing: emulator (2026-12-12)

The original hardware is broken, so all testing runs on a laptop. The reference is an emulator of the original dsPIC33 firmware, kept in the research repository and never shipped. Every DSP block in Syd Drums is compared against its output. Old recordings of the hardware, if any turn up, are used for an extra listening check of the analog output stage.

## 4. Triggering: from the DAW over MIDI, no built-in sequencer (2026-12-12)

Syd Drums has no built-in step sequencer in version 1. The DAW plays it over MIDI. The main target is Ableton Live 12.4.

Why: Live's clip editor, probability, groove pool, MIDI transformations and arrangement already do more than a built-in sequencer could. There is no tempo or transport sync to get wrong, and the time goes into the sound instead.

How it works:

- **Fixed note map**: channels 1 to 6 on C1 to F1 (MIDI notes 36 to 41), the same layout Ableton's Drum Rack uses, so pads and Push work without setup.
- **Clear in the UI**: every channel shows its note name and a light that flashes on each incoming hit.
- **Learn**: each channel has a learn button to assign a different note.
- **Velocity is the accent**: velocity drives level and most envelope depths (filter, timbre, bend, punch, the low-velocity decay). Each channel has a selectable velocity curve.
- **Chromatic mode (optional, per channel)**: the channel listens on its own MIDI channel and the note number sets the tone pitch, for melodic toms or bass-drum lines.
- **Per-hit variation (later, optional)**: MPE / VST3 note expression, so values such as slide and pressure per note can change parameters like decay or pitch for a single hit. This gives step-sequencer style "parameter locks" straight from the clip editor, without automation lanes.

## 5. Interface design process: Impeccable, choose from examples (2026-12-12)

The interface is designed only after the parameter list is final. The rule for that list: every sound parameter gets its own visible control, so there are no shift keys and no menu diving.

Steps:

1. **Parameter inventory**: the final list of everything that must be on screen, grouped per channel (Tone, Noise, Click, effects, mix) plus global controls, with ranges and which ones the DAW can automate.
2. **Design directions with Impeccable**: several distinct interface examples made with the Impeccable design workflow, published together on one web page so they can be compared side by side.
3. **Choice**: Erik picks a direction (or combines parts of several). That choice is recorded here.
4. **Build**: the chosen direction is worked out in detail and then implemented in the plugin.

## 6. Update check, shared with the other Lloyd Stellar plug-ins (2026-12-12)

Syd Drums includes [lloydstellar/update-check](https://github.com/lloydstellar/update-check), the same update check as the other Lloyd Stellar plug-ins (Thrift Store FM, Syd Vocoder and others): at most one request a day per computer for all plug-ins together, nothing about the user sent or kept, no downloads or installs.

What this means for Syd Drums:

- **Framework**: update-check requires JUCE and CMake, so Syd Drums is built with JUCE and CMake.
- **Integration**: `FetchContent` on a tagged release of update-check, `lloydstellar_add_update_check(SydDrums)`, `NEEDS_CURL TRUE` in `juce_add_plugin` (libcurl headers needed on Linux builds).
- **Id**: `syd-drums`, matching the page `lloydstellar.nl/syd-drums.html`. The release process adds `"syd-drums": "x.y.z"` to `updates.json` after the packages are online.
- **UI**: a small "UPDATE x.y.z" notice that opens the download page, plus a "Check for updates" toggle in the plug-in's menu. Both get a place in the interface design (decision 5).
- **Tests and CI**: `LLOYDSTELLAR_NO_UPDATE_CHECK=1` is set for CI and pluginval runs. The editor only starts the check when it runs inside a host.

## 7. License: AGPLv3 (2026-12-12)

Syd Drums is licensed under the GNU Affero General Public License v3.0, the same as Thrift Store FM. It fits JUCE's free open-source license (AGPLv3), and update-check is MIT, which is compatible. Any third-party code added later must be AGPLv3-compatible.
