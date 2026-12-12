# Plan: Syd Drums

A six-channel drum synthesizer plugin by Lloyd Stellar that reproduces the sound engine of the Nord Drum 2, with a new interface built for electro and techno in Ableton Live.

Updated 12 December 2026. Decisions are logged in [docs/decisions.md](docs/decisions.md); this plan builds on them.

## Decisions in short

- **Name**: Syd Drums, maker Lloyd Stellar. No "Nord" in the name, UI or visual design (decision 1).
- **Two repositories**: `syd-drums-research` (private forever: firmware, decompiled code, analysis) and `syd-drums` (this one: own code, spec, tests; public at release) (decision 1).
- **Own code**: the plugin is written from the functional spec (and the research notes where needed), never by translating decompiled code one to one. No firmware tables or addresses in this repository (decision 2).
- **Reference**: an emulator that runs the original firmware, kept in the research repository and never shipped. The hardware is broken, so all tests run on a laptop (decision 3).
- **Triggering**: from the DAW over MIDI, no built-in sequencer. Channels 1 to 6 on C1 to F1 (notes 36 to 41) (decision 4).
- **Interface**: designed with Impeccable after the parameter list is final. Every sound parameter has its own visible control: no shift keys, no menus (decision 5).
- **Update check**: lloydstellar/update-check, id `syd-drums` (decision 6).
- **Framework and license**: JUCE 9 and CMake, AGPLv3 (decisions 6 and 7).
- **Formats**: VST3, AU (macOS), LV2 (Linux), Standalone. No CLAP for now: Ableton Live 12.4 doesn't load it.
- **Quirks**: plain bugs of the original are fixed, deliberate character is kept (decision 8).
- **Brand**: logo and red `#B9031A` from Erik's logo, a clear typeface of our own choice for the interface (decision 9).

## Where we stand

The research is done. Summary, with the details in the research repository (`work/notes/`):

- **Hardware**: one Microchip dsPIC33E (512 KB flash) at 78 MIPS renders everything: six channels, no separate DSP. Audio goes over I2S to a codec at **38,085.9375 Hz** (78 MHz / 2048), no oversampling.
- **Arithmetic**: 16-bit fixed point with 40-bit saturating accumulators and convergent rounding. Clipping is the accumulator's saturation at full scale; there is no dither.
- **Signal flow per channel**: noise source → noise VCA → state-variable noise filter; tone model; tone + noise → distortion → click added → EQ → level and pan → stereo sum ×8 → clip.
- **Engine parts**, each described exactly and checked bit for bit against the original code running in an emulator:
  - Noise: one LCG feeding two noise streams shared by the six channels; a Chamberlin state-variable filter with seven types, cutoff 50 Hz to 17.1 kHz, Q 0.5 to 4.6.
  - Noise envelope: attack 0.12 ms to 2 s, decay 2 ms to 8 s (E, L, G), three LFO modes at 15 to 200 Hz, nine clap modes, the low-velocity decay (Dec Lo).
  - Tone: 38 waves on 13 models. A1 to A6 (table sine and corrected naive waveforms with a four-pole timbre lowpass), t1 (two pitch-dropping sines), r1/r2 (ten ring-modulated partials), F1 to F6 (three-operator FM and detuned two-operator stacks), C1 to C3 (six-square metallic bank with resonator, and an FM cymbal), H1 to H7, P1 to P4 and d1 to d9 (a bank of up to 16 sine partials with per-wave mode data).
  - Click: 36 types built from a noise burst, a fixed-length pulse and a gliding sine pair, through a one-pole filter.
  - Distortion (asymmetric waveshaper, sample-and-hold, ring modulation), EQ (flat gain plus band-pass), square-law level, mix and pan.
  - Echo: no delay line. It re-triggers the whole voice at lower velocity on a tempo grid, with a feedback curve or a fixed number of repeats.
  - Voice start: never resets a sounding voice; envelopes continue from their level and sine models keep their phase.
- **Bank format**: `.nd2_bank` is a ZIP of 50 programs; each program is six 28-byte channel records with 34 parameter fields and CRC-16 checks. The SysEx protocol is decoded too.
- **Emulators**: four partial emulators exist in the research repository. The most complete one decodes raw instruction words and runs the parameter handlers, voice start and the full render chain, at about one minute per second of audio.

Remaining uncertainty: two instruction details not verified on hardware (multiply-to-accumulator shift and divide rounding, at most 1 LSB of a 16-bit word), the random amplitude variation of some models (depends on a shared random generator), and the analog output stage after the codec, which isn't in the firmware.

## Architecture

```
MIDI ──► Voice manager ──► 6 channels at 38,085.9375 Hz, fixed point ──► Mix/pan ──► Resampler ──► host
(note map,  (velocity,      (noise + filter + envelope, tone model,       (stereo sum,  (to 44.1/48/
 learn,      echo events,    distortion, click, EQ)                         multi-out)    96 kHz)
 chromatic)  mute groups)
```

- `src/core/`: platform-independent engine without JUCE: the channel modules, the voice manager, the echo scheduler, the resampler and the bank/SysEx parser. Runs at the original rate in integer arithmetic, so it can match the original sample for sample.
- `src/plugin/`: the JUCE wrapper: parameters, state, presets, editor, update check.
- `src/tools/`: `syd-render` (program + MIDI file → WAV, used for tests and for comparison with the reference) and `syd-ui-snapshot` (editor to PNG without a window, as in Thrift Store FM).
- `tests/`: unit tests of the core (tuning, module responses, bank parsing, preset round trips) and golden renders produced by Syd Drums itself.

The comparison with the original firmware lives in the research repository: its scripts run `syd-render` and the reference emulator on the same input and compare the output. No reference audio from the original ever goes into this repository.

## Phases

Work goes phase by phase, with at most one or two agents at a time.

### Phase 1: functional spec (clean side)

- Gather the clean descriptions ("Part B") of every research note into `docs/spec/`, rewritten in our own words: one file per module (noise and filter, envelopes, each tone model family, click, distortion, mix/EQ/level/pan, echo, voice start and velocity, parameters and their ranges).
- The spec describes behaviour, including the arithmetic that matters for an exact match (word sizes, rounding, saturation, update rates), but no code and no firmware addresses.
- Tables become formulas with a stated maximum error, or a generator script with its fitted constants. Per-wave mode data (frequency ratios, strike amplitudes, decays) is described as the physical model's parameters.
- Parameter inventory: the full list of channel and global parameters with ranges, steps, display units and defaults. This list is also the input for phase 5.
- Quick check of the spec files for firmware addresses, transliterated code and copied tables before they are committed.

### Phase 2: reference emulator (research repository)

- Merge the four emulators into one, starting from the raw-word decoder.
- Port it to C++ for speed. Target: at least 10 times faster than now, so a full corpus renders in minutes.
- Our own bootloader stub (reset vector, interrupt table, startup), the initial RAM image, program loading into the chip's program memory, MIDI input through the serial port, and audio capture from the audio output buffer. The hardware details the firmware expects are documented in the research repository.
- Command-line tool: `nd2ref render --program x.nd2p --midi hits.mid --out ref.wav`.
- Test corpus: each module swept across its parameters, all 200 factory programs with a standard set of hits (velocity steps, retriggers, echo, mute groups), and random patches. Rendered once, stored in the research repository.

### Phase 3: DSP core

Built module by module from the spec, each one compared against the reference before the next starts:

1. Output stage, level, pan, mix, EQ, distortion (simple, and they frame everything else).
2. Noise source, noise filter, noise envelope (including LFO and clap modes, Dec Lo).
3. Voice start, velocity, click, echo scheduler, mute groups.
4. Tone models: A1 first (the simplest), then the partial bank (21 waves at once), then A2 to A6, FM and cymbals, t1, r1/r2.
5. Resampler from 38,085.9375 Hz to the host rate. Latency stays fixed and is reported to the host.

Targets: every module matches the reference bit for bit on the corpus (where the original uses its shared random generator, the statistics match instead). A full program render nulls against the reference except for those random parts.

Behaviour that differs on purpose (decision 8): sample-accurate note starts, simultaneous notes start together, echo repeats exactly on the tempo grid, level smoothing that reaches its target, and an option for independent noise per channel.

### Phase 4: plugin shell

- JUCE 9 + CMake, VST3, AU, LV2 and Standalone, on the same layout as Thrift Store FM.
- **Host parameters**: fixed IDs that never change, with spare ranges per channel. Names like `1 Tone Pitch` (not `C1`, which is a note name in Live). The same order in every channel, with an 8-control quick page first. Wave, filter type and other switches are automatable.
- **Hit-shaping parameters** (pitch, decays, envelope depths) are read at note start, the rest is smoothed. Stepped automation in Live then works as a per-hit change.
- **Proper begin/end edit messages** on every control, so Live records automation on first touch. Presets load as one state change with a single host refresh, not 220 parameter changes.
- **MIDI**: note map and learn per channel, velocity curves (the original's linear and five pad curves), chromatic mode per channel, optional poly aftertouch as a modulation source.
- **Two plugins from one code base**: Syd Drums (six channels in one instance) and Syd Drums Single (one channel, for one instance per Drum Rack pad, so Push, choke groups and per-pad tracks work the normal Live way; its 37 parameters all show in Live without configuring).
- **Outputs**: stereo main plus six optional stereo outputs. An output selector per channel (MAIN, OUT 1..6, default MAIN); a channel sent to its own output leaves the main mix.
- **Echo**: one global echo tempo with Sync to the host tempo (on by default) and a note division.
- **Presets**: kit presets and channel presets, a USER bank as JSON in the user's data folder (as in Thrift Store FM), next/previous buttons, INIT.
- **Randomizer** (decision 12): one button per channel and one for the whole kit, values drawn from real factory sounds, undo, store the result in the USER bank.
- **Import**: `.nd2_bank` and `.nd2p` files and Nord Drum 2 SysEx dumps, so owners can load their own banks.
- **Update check**: as in decision 6.
- **Ableton extras**: a ready-made Instrument Rack with the panel set up and 16 macros, and a six-pad Drum Rack. Live shows nothing for plugins with more than 64 parameters until they are configured, so these presets matter.
- Repository `CLAUDE.md` and `docs/BUILD_WINDOWS.md` with `scripts/build-windows.ps1`, so the Claude on Erik's Windows PC can build and install.

### Phase 5: interface

Following decision 5:

1. Parameter inventory from phase 1, grouped per channel (Tone, Noise, Click, effects, mix) plus global controls.
2. Several design directions made with Impeccable, published on one web page for side-by-side comparison. Input: the logo, the red `#B9031A`, the fonts from decision 9 (Michroma, Electrolize, Jura or Exo 2 for headings; D-DIN Condensed or Barlow Condensed for control labels and values; nothing else), the research in `docs/research/ui-and-daw-research.md`, and the layout from decision 15: a row of six channel tabs (each a small strip with name, MIDI note, hit light that auditions, mute/solo and meter) plus a KIT tab; the selected channel shown large with all its controls in signal-flow order (TONE, MIX, NOISE, CLICK, DIST, EQ, ECHO, OUTPUT), labels that follow the selected wave, values with units, live envelope and filter drawings, and a read-out of the last touched parameter.
3. Erik picks a direction; the choice goes into `docs/decisions.md` and a `DESIGN.md`.
4. Build it in JUCE: resizable, HiDPI, drawn at a fixed design size and scaled. The update notice and the "Check for updates" menu item get their place, the `lloydstellar.nl` link sits in the bottom-right corner, and mouse handling follows decision 14 (drag and wheel on knobs, lists and presets; double-click to reset; click to type a value; right-click menu; audition by clicking a channel's hit light).

### Phase 6: sounds

- FACTORY bank: the 200 Clavia factory programs, unchanged, with our own names and possibly a new order, documented in `docs/presets.md` (decision 13).
- TECHNO/ELECTRO bank: shared presets from other users where the license or the author allows it, completed with our own sounds (decision 13).
- A small set of starting points per channel type (kick, snare, clap, hats, toms, percussion), so the Channel presets are useful from day one.

### Phase 7: validation

- Comparison scripts in the research repository on every change to the core: module corpus and factory program renders.
- `pluginval --strictness-level 10` with `LLOYDSTELLAR_NO_UPDATE_CHECK=1` (Linux here; macOS and Windows once the repository is public), `auval` on macOS.
- CPU check: six channels with the heaviest models (partial bank, FM) at 48 and 96 kHz.
- Listening checks against old recordings of Erik's unit, if any turn up. If the unit gets repaired: measure the analog output stage and add it as a final filter.

### Phase 8: manual and website

Starts only when everything works and the interface is final, so the screenshots don't go out of date.

- An extensive English manual: installation per platform, the interface tab by tab, every parameter with its range and unit, the waves and click types explained, the echo and mute groups, MIDI and DAW use (note map, Kit and Single channel modes, multi-out, the Ableton Rack presets), presets and the randomizer, and the update check.
- **Plain, simple English**, written for musicians, not engineers. Short sentences mixed with longer ones, concrete examples ("turn DECAY to 12 for a tight closed hi-hat") instead of general claims. It follows Erik's writing rules (in his `~/.claude/CLAUDE.md`, to be copied into this repository's `CLAUDE.md` in phase 4):
  - no em dash or en dash as a pause: use a comma, full stop, colon or brackets;
  - none of the words on the avoid list (such as delve, crucial, seamless, robust, leverage, enhance, unlock, navigate, journey, moreover, furthermore, in conclusion);
  - no "not X, but Y" constructions (at most once), no lists of three for the sake of it, no inflated importance, no dramatic short sentences, no build-up phrases;
  - no introduction that announces the text and no closing summary that repeats it;
  - plain paragraphs more often than bold-headed bullet lists, and bold only where it's really needed;
  - no emoji, no invented facts or numbers.
  Every chapter is checked against these rules before the PDF is built.
- Source in `docs/manual/manual.src.html`, built to HTML and **PDF** the same way as Thrift Store FM (`scripts/manual/build_manual.sh`). Screenshots are made by Syd Drums itself with `syd-ui-snapshot`; figures (envelopes, filter curves, wave spectra) come from real renders.
- The PDF goes into every download package (phase 9) and the build script runs again after every interface change.
- Page `lloydstellar.nl/syd-drums.html`.

### Phase 9: release

- Audit the full git history of this repository for anything from the research side.
- Go public at a beta (0.x) after the history audit, so macOS and Windows can be built for free on GitHub (decision 16). No macOS or Windows builds before that.
- Packages for download from lloydstellar.nl, each a folder `Syd Drums <version>` with the plugin, `INSTALL.txt`, `LICENSE.txt`, `THIRD-PARTY-NOTICES.txt` and the PDF manual:
  - macOS: `Syd-Drums-<version>-macOS.zip` with the `.pkg` installer that puts VST3, AU and the Standalone app in the right places (decision 16).
  - Windows: `Syd-Drums-<version>-Windows.zip` (manual workflow or Erik's PC).
  - Linux: `Syd-Drums-<version>-Linux-x86_64.tar.gz` (`scripts/package-linux.sh`).
- Make the repository public, put the packages online, then raise `syd-drums` in `updates.json`.

### Later (1.x)

- Per-hit random variation of pitch, decay and noise colour (Live can only vary velocity).
- Eight internal macros and an A/B kit morph, built as modulation so they don't clutter Live's parameter list.
- Undo/redo and A/B compare.
- Drag a rendered hit or pattern out to the DAW as audio.

## Open questions for Erik

Answered on 12 December 2026 (decisions 10 and 11): keep the bend behaviour, keep per-hit random variation with our own simple generator, offer the two hidden waves as extras, no old banks or recordings exist, and there will be a USER bank.

Preset banks: settled in decision 13.

Parameter inventory questions (Single plugin, echo tempo, CCs, Master default, outputs): settled in decision 17.

## Risks

- **Instruction details**: the multiply-to-accumulator shift and divide rounding are taken from Microchip's manual, not measured. The effect is at most 1 LSB of a 16-bit word.
- **Analog output stage**: not in the firmware and not measurable without the hardware. The digital output will match; the colour of the codec and output circuit is unknown.
- **Code boundary**: the more exact the implementation, the closer it comes to the original code. Writing our own code from the spec, regenerating tables, and keeping all research material out of this repository are the safeguards.
- **Emulator speed**: the corpus needs a fast reference. If the C++ port is slow to get right, the per-module comparisons in the research repository still work with the Python emulators.
- **Mac without signing**: without an Apple Developer account macOS blocks the plugin until the user allows it. That goes into the installation instructions.
