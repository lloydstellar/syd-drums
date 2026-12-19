# How Syd Drums is tested

This page lists what is checked before a release and how to run the checks yourself. It is written for the manual's "About" chapter and for anyone building from source.

## The sound engine

The engine runs at the original instrument's sample rate (38,085.9375 Hz) in integer arithmetic. Every part of it (noise and filter, envelopes, the 40 tone waves, click, distortion, EQ, echo, mute groups) was compared sample for sample with a reference of the original instrument, kept outside this repository. All 389 factory and artist programs, 120 random patches and the wave changes made while a note sounds came out identical. The unit tests in `tests/` check the parts the original does not have, such as sample-accurate note starts, echo repeats on the exact tempo grid and independent noise per channel. They also cover the master effects of version 0.10.0: the oversampling filters (flat to 0.44 of the sample rate, images at least 90 dB down for content up to 0.3 of it), the bypass (all off leaves the signal untouched), block-size independence, no click when an effect is switched on, and what each control does to test signals.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 6
ctest --test-dir build
```

## The plugin

`syd-plugin-check` (and `syd-plugin-check-single` for Syd Drums Single) runs the plugin the way a host does, without a DAW. It plays MIDI notes at known positions and compares the plugin's output with the bare engine, converted to the host rate by the same resampler. The two must be equal in every sample. This is checked at 44.1, 48 and 96 kHz, with host blocks from 1 to 4096 samples, for every kit in the FACTORY and TECHNO/ELECTRO banks.

The same program checks:

- Echo Sync: with the host at 120 and 128 BPM, every repeat at 1/8 and 1/16 D starts within one engine sample of the grid.
- Outputs: a channel sent to OUT 3 is silent on MAIN, plays on MAIN again when the host turns OUT 3 off, and can be moved between outputs while it sounds.
- Mute groups, chromatic mode, the six velocity curves, the MIDI channel filter and MIDI learn.
- Syd Drums Single plays on any note from any MIDI channel.
- A kit change while channels are ringing: the old wave fades out in about 27 ms without a click, and nothing keeps sounding afterwards.
- Saving and restoring the plugin state, a state from the other plugin being ignored, and kits stored in the USER bank (in a temporary folder, never your own bank).
- The preview of the preset browser: a sound or kit you click plays without changing the kit, the undo history, the hit lights or the meters; it stops by itself once it is silent, fades out in about 7 ms when stopped, and afterwards the plugin sounds exactly like one that never played a preview.
- The master effects: with Compressor, Drive, Crunch and Transients turned on and changed while the kit plays, the main output must equal the engine's output run through the same effects, sample for sample, at 44.1 and 96 kHz and with any block sizes. A channel on its own output stays untouched, and once the effects are off again the main output is the engine's, bit for bit.
- Real-time safety: while the audio is processed, the program counts every memory allocation and every lock. There must be none, even with 2,000 notes arriving in the same sample.

`syd-ui-snapshot --selftest` adds the parameter list, the names hosts show, the latency at each sample rate, and RANDOM KIT: the kit is then called RANDOM KIT (also after saving and reopening), and undo brings back the kit and name from before. It checks the master effects in kits and the KEEP FX switch: a kit load leaves the effects alone while the switch is on and brings the kit's own effects while it is off (built-in kits turn them off), undo brings them back, and a project saved with 0.10.0 opens with the switch on and renders bit for bit as before. In Syd Drums Single it stores a USER sound and reads it back. In Syd Drums it sends every channel to its own output and back, and checks the default setup: a new instance starts with it, a project's state always brings its own setup, and after clearing it new instances start with notes 36 to 41 on MAIN again. It also checks that the fonts and the logo are freed when the last plugin window closes. In 0.10.0 and earlier they stayed loaded until the host unloaded the plugin, and on Windows that crashed Cubase and FL Studio when a project was closed.

```sh
cmake -S . -B out/plugin -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYD_BUILD_PLUGIN=ON
cmake --build out/plugin -j 6
LLOYDSTELLAR_NO_UPDATE_CHECK=1 ctest --test-dir out/plugin
```

Both plugins also pass `pluginval` at strictness level 10 (VST3 and LV2) and Steinberg's VST3 validator.

## CPU load

`syd-plugin-check --cpu` measures the audio processing with all six channels on one wave, each channel hit every 60 ms. On an Intel Core i7-1195G7 laptop (December 2026) the heaviest wave (A5) takes about 5.8 % of one core at 48 kHz and 6.4 % at 96 kHz, whatever the host block size from 32 to 1024 samples. A kit with nothing sounding takes about 2.3 %. The master effects add about 1.3 % of one core at 44.1 kHz with all four on (measured with `syd-render --rate`; Drive alone about 0.7 %), and nothing when they are off.

`syd-plugin-check --ui-cpu` (under `xvfb-run -a` on Linux) measures the open editor. With meters and hit lights moving it takes about 4 % of one core, and about 1.5 % when nothing plays.
