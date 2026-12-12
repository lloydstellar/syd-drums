# Engine API for the plugin shell

`syd::Engine` (`Engine.h`) is the only entry point. Everything below is called from the audio thread unless stated otherwise; the engine does no locking and no allocation in `renderFrame` except for the small event queues (bounded in practice by the number of note events per frame). Construct with `Engine(false)` in the plugin; `Engine(true)` is reference mode, for the test suite and `syd-render --reference` only.

## Time

`renderFrame(FrameOutput& out)` renders one frame at Fs = 38,085.9375 Hz. `out[0]` is MAIN, `out[1..6]` are OUT 1..OUT 6, `[0]`/`[1]` left/right, signed 32-bit with full scale 2^31.

A note event or setting change made between two `renderFrame` calls applies to the next frame. In normal mode a note started this way starts at the boundary before that frame, sample-accurately (voice.md 4, decision 8). So for a host event at engine time `t`, call `noteOn` before rendering frame `ceil(t)`.

## Notes

| Call | Meaning |
|---|---|
| `noteOn(int ch, int velocity)` | Trigger channel `ch` (0..5) with MIDI velocity 1..127; 0 is ignored (note-off). Pitch offset 0. The velocity curve of the channel is applied at the start |
| `noteOnNote(int midiNote, int velocity, int midiChannel)` | Raw MIDI note-on, `midiChannel` 1..16: chromatic channels on that MIDI channel trigger with pitch offset `2 * (note - 60)`; otherwise, if the global MIDI channel is omni or matches, every channel whose MIDI Note equals `midiNote` triggers (voice.md 2). Velocity 0 is ignored |
| `audition(int ch)` | `noteOn(ch, 80)`, the UI hit light click (decision 14) |
| `uint32_t hitCount(int ch) const` | Counts accepted hits per channel (MIDI and audition, not echo repeats). Atomic, safe to poll from the editor thread; flash the light when it changes |

## Parameters and settings

| Call | Range |
|---|---|
| `setParam(int ch, Param p, int value)` | stored range of `p` (parameters.md 3), clamped |
| `setProgram(const Program&)` | all six channels; does not touch the echo tempo (call `setEchoTempo(program.echoTempo())` on import, decision 17) |
| `setMasterLevel(int)` | 0..127 |
| `setMute(ch, bool)`, `setSolo(ch, bool)` | channel strip |
| `setOutput(ch, int bus)` | 0 = MAIN, 1..6 |
| `setBusEnabled(int bus, bool)` | 1..6; a disabled bus plays on MAIN |
| `setIndependentNoise(bool)` | global, default off |
| `setEchoSync(bool)` | global, default on |
| `setEchoTempo(int stored)` | 0..570 (30..1000 BPM) |
| `setEchoDivision(int index)` | 0..10: 1/2, 1/4 D, 1/4, 1/4 T, 1/8 D, 1/8, 1/8 T, 1/16 D, 1/16, 1/16 T, 1/32 |
| `setHostTempo(double bpm, bool valid)` | host tempo for Echo Sync; `valid = false` falls back to Echo Tempo |
| `setMidiChannel(int)` | 0 = omni, 1..16 |
| `setMidiNote(ch, int note)` | 0..127, default 36..41 |
| `setVelocityCurve(ch, int)` | 0 = LIN, 1..3 = LOG 1..3, 4..5 = OFFSET 1..2 |
| `setChromatic(ch, bool)`, `setChromaticChannel(ch, int)` | MIDI channel 1..16, default the channel number |

Hit-shaping parameters (parameters.md, Read = hit) are latched at each trigger in normal mode, so a change acts on the next hit. Wave is the exception in one respect: a new value gives the sounding note a fast release at once, and the new wave is selected 1016 frames later or at the next hit, whichever comes first (tone-common.md 2.1). Re-sending the same Wave value does nothing.

## Additions beyond the agreed contract

Added, nothing renamed or removed:

- `setLearn(int ch, bool armed)`, `learnArmed(ch)`, `midiNote(ch)`: MIDI Note learn (voice.md 2). The next note-on that reaches the note map sets the channel's MIDI Note, triggers it and disarms. Read `midiNote(ch)` back to store it in the plugin state.
- `audition(int ch)`.
- `globals()`: the current global settings.
- Reference mode and test access (not for the plugin): `setReferenceClocks`, `setNoiseState`, `noiseState`, counters, `voiceStarts()`, and const access to the noise, click and echo state.
- Tone models (`Tone.h`): `tone(ch)` gives const access to a channel's `ToneChannel` (increments, block exponent, model state), for tests and the comparison tools. `setToneRandom(ToneRandom*)` replaces the per-hit random values of the tone models (tone-common.md 11) with another source, for tests and the bit-exact comparison; `nullptr` restores the engine's own generator. Called from the audio thread like everything else; the plugin never needs it.
- `FrameTaps::input`: the tail input (tone + noise) of each channel before the division by 4.
- `finishWaveSwitches()`: completes every pending wave switch now (tone-common.md 2.1). The reference renderer's program load switches at once, before the other parameters; `setProgram` does the same in reference mode, and tests and tools that set parameters one by one set Wave, call this, then set the rest. The plugin does not need it (a hit completes the switch anyway).
- `RefClocks::waveDue`: phase of the wave clock in reference mode.
