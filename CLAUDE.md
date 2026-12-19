# Syd Drums

A six-channel drum synthesizer plugin by Lloyd Stellar (VST3, AU, LV2, Standalone; no CLAP for now) that reproduces the sound engine of the Nord Drum 2. License AGPL-3.0. Never use "Nord" in the product name, interface or visual design (decision 1).

Read first:

- `PLAN.md`: approach, architecture and phases
- `docs/decisions.md`: every decision so far, with the reasons
- `docs/spec/`: the functional spec the engine is written from; `parameters.md` is the full parameter list

## Rules

- This repository holds only our own code, the spec and tests. Never put firmware, decompiled code, firmware tables, firmware addresses or Clavia files here (decisions 1 and 2). The research lives in the private `syd-drums-research` repository; the plugin never needs it.
- Everything in the plugin (interface, code, comments, preset data) and all documentation is in English.
- The core (`src/core/`) is plain C++20 without JUCE.
- Host parameter string IDs (`c1_tone_pitch`, `master_level`, ...) are permanent once released: never rename one. New parameters take a spare slot and a higher version hint (parameters.md 5.2).
- Windows and macOS are not built until the repository is public (decision 16). GitHub workflows only ever start by hand (`workflow_dispatch`).
- Commits as `Lloyd Stellar <342993767+lloydstellar@users.noreply.github.com>`.

## Layout

- `src/core/`: the engine at 38,085.9375 Hz in integer arithmetic. `MasterFx` (Compressor, Drive, Crunch, Transients; float, at the host rate, not part of the original) also lives here so the unit tests and `syd-render --rate` can use it. `Engine.h` is the entry point. `Resampler` converts to the host rate (exact rational ratio, Kaiser-windowed sinc, 64 taps at the engine rate, fixed latency of 38 to 162 host samples depending on the rate).
- `src/plugin/`: the JUCE wrapper.
  - `PluginProcessor`: host parameters (APVTS), the setup that is not a host parameter (MIDI notes, velocity curves, chromatic mode, outputs, MIDI channel), state, kit loading, MIDI and the audio path. The default setup for new instances (decision 25) lives in `Default Setup.json` next to the USER bank; a restored state never uses it. Built twice from the same sources: `SydDrums` (219 parameters, stereo main plus six optional stereo outputs) and `SydDrumsSingle` (`SYD_SINGLE=1`: channel 1 only, 41 parameters, stereo out). The master effects (decision 23, `docs/spec/master-fx.md`) run on the main output after the resampler.
  - `ParamSpec`: the host parameter table (IDs, names, labels, ranges, host list order) and the display text of every value (parameters.md sections 4 and 5). Plain C++.
  - `EngineBridge`: the plugin's only door into `syd::Engine`. Engine functions that don't exist yet are detected at compile time and become no-ops; `EngineBridge::missingEngineFunctions()` lists them (the self test prints it).
  - `Kit`, `UserBank`: kit presets and the USER bank (`Lloyd Stellar/Syd Drums/User Bank.json` in the user's data folder, decision 11). Kits store the master effects; they load only while KEEP MASTER FX is off (decision 24). `UserSounds` (in `UserBank.h`): the USER sounds of Syd Drums Single, `User Sounds.json` next to the bank. The tools point it (and `Interface.settings`) at a temporary folder with the environment variable `SYD_DRUMS_TEST_DATA_DIR`.
  - `Presets`: the built-in FACTORY and TECHNO/ELECTRO banks, the channel presets and the sound library of the preset browser (every distinct channel of the presets and kits, by role), JSON in `src/plugin/presets/` embedded as binary data. Generated in the research repository (`work/scripts/make_presets.py`); don't edit by hand. Sources and credits: `docs/presets.md`.
  - `PluginEditor`: the interface in the Club flyer look (decision 18, sketches in `docs/design/`, direction contract in `.impeccable/surfaces/`): KIT page and six channel pages (Syd Drums Single: one channel page), drawn at 1440 x 900 and scaled as a whole, the size remembered per user (`Interface.settings` next to the USER bank). The preset browser (`ui/Browser`, opened by a click on the preset name), import of `.nd2p`/`.nd2_bank` by menu or drag and drop, update notice and "Check for updates" in the MENU of the status strip.
  - `ui/`: the parts of the editor. `Theme` (colours, the embedded fonts Michroma and Barlow Condensed, the logo, menus and tooltips), `Controls` (every control on a host parameter follows decision 14: drag, wheel, double-click reset, click to type, right-click menu with the host's entries, begin/end gestures, one undo step per edit), `Drawings` (tone and noise envelopes, filter curve, from the spec formulas), `Pages` (status strip, header, KIT page, channel page), `Browser` (the preset browser over the page: KITS and SOUNDS, preview by click or arrow keys, load by double-click or Enter), `UiText` (labels that follow the wave, full value names).
  - Themes and level drawings (decision 21): `Theme` holds three palettes (red, the default, black and white); `ui::theme::current()` returns the colours in use and every paint reads its colours there. The choice is the `theme` entry of `Interface.settings`. The tone and noise drawings in `Drawings` are measured: `HitLevels` renders one hit on an engine of its own (not the playing one, so it is the second user of `syd::Engine` besides `EngineBridge`) on the `HitAnalyser` thread, never the audio thread.
  - `Randomizer`: decision 12, a new channel sound put together section by section from the FACTORY bank's channels.
- `src/tools/`:
  - `syd-render`: program and hits to WAV, for tests and the comparison with the reference. `--rate HZ` resamples to a host rate as the plugin does and applies the master effect keys (`--set master_drive=40`).
  - `syd-resampler-check`: measures the resampler (passband, images, latency, block-size independence, event timing, speed). Part of `ctest`.
  - `syd-ui-snapshot out.png [scale] [--page N] [--width W] [--mute N] [--solo N] [--hover] [--browser kits|sounds [--entry N]]`: the editor as a PNG without a window (page 0 = KIT, 1..6 = channel; width 1100 for a laptop size; `--browser` opens the preset browser over the page; run under `xvfb-run -a`). `--selftest` checks the processor (parameter count and order, names, state round trip, kit load, latency, block-size independence). `syd-ui-snapshot-single` does the same for Syd Drums Single. Part of `ctest` when the plugin is built.
    More options: `--theme red|black|white` (default: the user's choice), `--kit B:I` (built-in kit I of bank B), `--set ID=V` (a host parameter, repeatable). The snapshot waits for the level drawings.
  - `syd-plugin-check`: the processor in an offline host (PLAN phase 7): plugin output equal to the engine resampled by the same Resampler (44.1/48/96 kHz, block sizes 1..4096, every built-in kit), Echo Sync on a host tempo, outputs, mute groups, chromatic mode, velocity curves, MIDI channel and learn, kit loads while sounding, state and USER bank (in a temporary folder, `SYD_DRUMS_TEST_DATA_DIR`), the preset browser's preview (leaves the kit, undo and meters alone, ends and stops cleanly, output afterwards equal to a plugin that never previewed), the master effects (main output equal to the engine run through `syd::MasterFx`, OUT n untouched, bit-exact again once off), and real-time safety (malloc, free and mutex locks are counted during processBlock). `--cpu` measures processBlock, `--ui-cpu [page [idle]]` the editor in a window (under `xvfb-run -a`). `syd-plugin-check-single` does the same for Syd Drums Single. Part of `ctest` when the plugin is built. What is tested, for users: `docs/testing.md`.
- `tests/`: unit tests of the core.

Plugin identity: manufacturer code `Lstl`; Syd Drums `Sdrm`, `com.lloydstellar.syddrums`, LV2 URI `https://github.com/lloydstellar/syd-drums`; Syd Drums Single `Sdrs`, `com.lloydstellar.syddrumssingle`, LV2 URI `https://github.com/lloydstellar/syd-drums/single`. Never change these after a release: hosts would treat the plugins as new ones.

Update check: the module `lloydstellar/update-check` (MIT, own repository, FetchContent on a fixed tag), id `syd-drums` (decision 6). Read its `CLAUDE.md` and `README.md`. On Linux this needs `NEEDS_CURL TRUE` and the libcurl headers; libcurl is loaded only when the check runs. Tests and pluginval run with `LLOYDSTELLAR_NO_UPDATE_CHECK=1`. Build against a local working copy with `-DFETCHCONTENT_SOURCE_DIR_LLOYDSTELLAR_UPDATE_CHECK=<path>`.

## Building

Linux (development happens here). The core and its tests:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 6
ctest --test-dir build
```

With the plugins (`SYD_BUILD_PLUGIN` is off by default; the JUCE build is heavy, keep it at 6 jobs or fewer):

```sh
cmake -S . -B out/plugin -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYD_BUILD_PLUGIN=ON
cmake --build out/plugin -j 6
LLOYDSTELLAR_NO_UPDATE_CHECK=1 ctest --test-dir out/plugin
```

`out/` is ignored by git. Add `-DSYD_BUILD_SINGLE=OFF` to skip Syd Drums Single. To reuse JUCE sources that are already on disk: `-DFETCHCONTENT_SOURCE_DIR_JUCE=<path to JUCE 9.0.6>`.

Results in `out/plugin/SydDrums_artefacts/Release/` (`VST3/`, `LV2/`, `Standalone/`) and the same under `SydDrumsSingle_artefacts/`.

Validation:

```sh
LLOYDSTELLAR_NO_UPDATE_CHECK=1 xvfb-run -a pluginval --strictness-level 10 --validate-in-process "out/plugin/SydDrums_artefacts/Release/VST3/Syd Drums.vst3"
vst3-validator "out/plugin/SydDrums_artefacts/Release/VST3/Syd Drums.vst3"
```

Windows: on Erik's own PC, see `docs/BUILD_WINDOWS.md` (`scripts/build-windows.ps1`).

Release packages (PLAN phase 9, decision 16), each a folder `Syd Drums <version>` with the plugins, `packaging/INSTALL.txt`, `LICENSE.txt`, `THIRD-PARTY-NOTICES.txt` and `docs/manual/Syd-Drums-Manual.pdf`; the version comes from `project(VERSION)`:

- Linux: `scripts/package-linux.sh` builds in an Ubuntu 22.04 container (Docker, `packaging/linux/Dockerfile`) and writes `dist/Syd-Drums-<version>-Linux-x86_64.tar.gz`.
- macOS: the workflow `macOS build` (`.github/workflows/macos.yml`, started by hand) builds universal binaries (`CMAKE_OSX_DEPLOYMENT_TARGET` 11.0, set before `project()`), makes the `.pkg` with `packaging/macos/make-pkg.sh`, installs it on the runner and runs auval; artifact `Syd-Drums-<version>-macOS.zip`.
- Windows: the workflow `Windows build` (`.github/workflows/windows.yml`, started by hand) runs `scripts/build-windows.ps1 -Package` and pluginval on both VST3s; artifact `Syd-Drums-<version>-Windows.zip`.

All three refuse to package without the manual PDF unless told it is a test run (`--allow-missing-manual`, `-AllowMissingManual`, or the workflow's checkbox). After a change to the licences or fonts, regenerate the notices with `scripts/make_notices.py`.

## How the plugin keeps time

- Host sample `h` is engine time `h * Fs / F_host`, exact. The resampler's latency is a whole number of host samples and is reported to the host.
- Note-ons start before the engine frame `ceil(h * Fs / F_host)` (voice.md 4); they wait in a small queue until the resampler asks for that frame.
- Parameter and setup changes of a host block take effect at the engine frame of the block's first sample, before any note of the block. A kit load or state restore is taken as one change (a sequence counter keeps the audio thread from applying half of it).
- A Wave change normally fades the old wave out first (about 27 ms, tone-common.md 2.1). The first block after `prepareToPlay` selects its waves at once, since nothing sounds yet, so a fresh instance renders exactly like `syd-render` with the same kit.
- Outputs that no channel is routed to are not resampled (they stay zero); an output keeps running for one resampler window after its last channel leaves.
- The output depends only on the sample position, not on the host block size; the self test checks this.

## Writing for users

Texts for users (README, manual, release notes, interface text) follow Erik's writing rules:

- No em dash, and no en dash as a pause. Use a comma, full stop, colon or brackets.
- None of these words: delve, deep dive, tapestry, testament, pivotal, crucial, intricate, underscore, landscape, realm, foster, enhance, leverage, seamless, robust, elevate, unlock, empower, navigate, embark, journey (figurative), ever-evolving, moreover, furthermore, additionally, in conclusion, overall, at the heart of, game-changer, cutting-edge, quietly.
- No "not X, but Y" constructions (at most once), no lists of three for the sake of it, no inflated importance, no dramatic short sentences, no build-up phrases ("Here's the thing:").
- No introduction that announces the text and no closing summary that repeats it.
- Plain paragraphs more often than bold-headed bullet lists; bold only where it is really needed.
- No emoji, no invented facts or numbers. Concrete examples instead of general claims.
