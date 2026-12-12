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

## 8. Known quirks of the original: fix, don't copy (2026-12-12)

Where the original engine has a plain bug, Syd Drums fixes it instead of reproducing it. The first one: the original's level smoothing rounds down, so after a program change a rising level settles slightly short of its target. Very low channel levels come out silent and low levels a couple of dB too quiet. Syd Drums' level smoothing reaches the exact target.

Deliberate character (saturation, the distortion curves, the echo that re-triggers the voice) is reproduced as is. Each quirk found later gets an entry here with the choice made.

Timing quirks, all fixed (2026-12-12). They come from the original hardware's limits, not from its sound design:

- **Note starts**: the original starts voices on a 2380 Hz grid, up to 0.4 ms late. Syd Drums starts them sample-accurately at the MIDI event's position in the buffer.
- **Simultaneous notes**: the original handles one MIDI event per 0.8 ms, so six hits at once spread over about 5 ms. Syd Drums starts them together.
- **Echo timing**: the original quantizes repeats to a 750 Hz clock, spaces simultaneous repeats 2.5 ms apart and drifts slightly. Syd Drums places every repeat exactly on the tempo grid. The echo's character (re-triggering the voice, the feedback curve, fixed repeat counts) stays the same.

Kept as in the original, with an option (2026-12-12):

- **Shared noise streams**: the original has two noise streams for six channels (channels 1, 3, 5 share one, channels 2, 4, 6 the other). Layered noise on channels of the same group adds up correlated (+6 dB instead of +3 dB) and stays mono when panned apart. Syd Drums reproduces this by default. A global option "Independent noise per channel" gives each channel its own stream for a wider stereo image.

## 9. Brand: logo and colours (2026-12-12)

Erik made the logo: [assets/brand/syd-drums-logo.png](../assets/brand/syd-drums-logo.png) (4178 x 896, white lowercase "syd drums" with the line "lloyd stellar percussion plugin" on red).

- **Background red**: `#B9031A`, measured from the logo. This is the reference red for the plugin interface, the manual and the website page.
- **Foreground**: white (`#FFFFFF`).
- The logo is the input for the Impeccable design step (decision 5): every design direction uses this red and the logo, and the manual and other documents follow the same colours.
- **Interface typeface**: free choice, not tied to the logo's typeface. Pick a clear, highly legible face that reads well at small sizes on a plugin panel.
- The interface is designed from scratch as a modern VST3/AU plugin and looks nothing like the hardware's panel.
