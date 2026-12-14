# Syd Drums functional specification

This folder describes the Syd Drums sound engine well enough to build it from scratch. It is a clean-room description: behaviour, math, word widths, rounding and update rates. It contains no code from the original instrument and no copied tables. Where the original uses a stored table, this spec gives a formula that regenerates it exactly, or, for the few tables that are pure design data without a closed form, a fitted function plus a short list of corrections that together reproduce every entry. Every place where the spec is still not exact is listed under "Remaining gaps" at the end of each file and collected at the end of this file. The fit and verification scripts live in the private research repository.

## Files

| File | Contents |
|---|---|
| `README.md` | This file: conventions, frame grid, signal flow, render order, global list of remaining gaps |
| `parameters.md` | Complete parameter inventory: every channel and global parameter, ranges, display, defaults, storage in `.nd2p`, CC numbers, automation, host parameter IDs, the KIT quick page, import formats |
| `voice.md` | Note starts, MIDI handling, note map, chromatic mode, velocity and curves, retrigger, mute group and choke |
| `noise.md` | Noise source (two shared streams, independent option), noise VCA, noise filter (7 types), cutoff, resonance and gain mapping |
| `envelopes.md` | Noise envelope: attack, decay E/L/G, Dec Lo, LFO1..3, CLP1..9, choke release |
| `click.md` | The click generator and its 36 types |
| `echo.md` | The re-trigger echo: tempo grid, feedback curve, repeat counts, mute group interaction |
| `effects-and-output.md` | Mix law, distortion (driv, Srr, rinG), click insertion, EQ, level, pan, master, smoothing, output scaling and clipping, multi-out, resampling |
| `master-fx.md` | The master effects on the main output (Compressor, Drive, Crunch, Transients): not part of the original, added in version 0.10.0 (decision 23) |
| `tone-common.md` | What all tone models share: wave list, pitch, bend, punch, velocity terms, amplitude and timbre envelopes, Dec Lo, retrigger, Mix tone gain, random variation, the shared sine table |
| `tone-analog.md` | A1..A6 |
| `tone-tbridge-ring.md` | t1, r1, r2 |
| `tone-fm.md` | F1..F6 and C3 |
| `tone-cymbal.md` | C1, C2 |
| `tone-partials.md` | H1..H7, P1..P4, d1..d9 and the two extra waves |

## Conventions

### Sample rate and time

- The engine runs at **Fs = 78,000,000 / 2048 = 38,085.9375 Hz**. One output sample is called a **frame**.
- Slower update rates are integer divisions of Fs: Fs/2 = 19,042.97 Hz (written F2), Fs/4 = 9,521.48 Hz, Fs/16 = 2,380.37 Hz, Fs/32 = 1,190.19 Hz, Fs/256 = 148.77 Hz. They run on the frame grid described below.
- The engine always runs at Fs, whatever the host rate is, and is resampled to the host rate at the very end (`effects-and-output.md`, section "Resampling").

### Numbers and fixed point

The engine is integer arithmetic. Notation used throughout:

| Notation | Meaning |
|---|---|
| Q15 | signed 16-bit word `x`, value `x / 32768`, range -1.0 to 32767/32768. "1.0" in a Q15 context means 32767 unless stated otherwise |
| Q31 | signed 32-bit word, value `x / 2^31` |
| ACC | 40-bit signed accumulator, value `x / 2^31`, range -256.0 to just under +256.0. Sums are formed in an ACC and saturate at the 40-bit limits |
| `a * b` (fractional) | product of two Q15 words as a Q31 value: the integer product shifted left by one bit, held in an ACC (so -1.0 x -1.0 = +1.0 is representable) |
| `rnd(A)` | convergent rounding of an ACC to Q15: round `A / 2^16` to the nearest integer, ties to even |
| `sat16(x)` | clamp to -32768..32767 |
| `qmul(a, b)` | `sat16(rnd(a * b))`, the usual Q15 product. Equal to `round_half_even(a*b / 32768)` clamped |
| `qsq(a)` | `qmul(a, a)` |
| `floor`, `round` | `round` means round half to even unless a section says otherwise |
| `hi16(s)`, `lo16(s)` | upper and lower 16 bits of a 32-bit word |
| `a..b` | inclusive integer range |

Rule of thumb from the original: every value stored to a 16-bit state is rounded (convergent) and saturated; sums and products in between keep full 40-bit precision. Sections state where they differ.

Two details of the original's multiply and divide instructions were taken from the chip maker's documentation and never measured on hardware: how a mixed signed/unsigned multiply into the accumulator fills the low bits, and the rounding of the fractional divide. The reference emulator uses the documented behaviour, so Syd Drums matches the reference either way; against real hardware either could change at most one LSB of a Q15 result.

### What "exact" means

Syd Drums is checked against a reference emulator of the original instrument (kept outside this repository). A block is **exact** when, for the same program, the same note events and the same noise generator start state, it produces the same integer words as the reference in every frame. The comparison runs in **reference mode** (below). The only planned exceptions are the tone models that use per-hit random variation (decision 10): there the statistics must match, not the sequence.

### Reference mode

Decision 8 fixes some timing quirks of the original. The fixes change the output, so for the bit-exact comparison the engine has a **reference mode** that is only reachable from the command-line renderer and the test suite, never from the plugin interface. In reference mode:

1. Note starts are deferred to the next frame boundary where the frame counter becomes `n ≡ 8 (mod 16)` (`voice.md`).
2. Incoming note events are processed one at a time, at most one per 1/1250 s, in arrival order.
3. Level, pan and master gains use the original smoother that rounds down and stops short of a rising target (`effects-and-output.md`).
4. Echo repeats run on the original's 749.9423 Hz and 400 Hz ticks with a single first-in first-out queue (`echo.md`). The phases of these two ticks relative to the frame counter are set by the test.
5. Edits of hit-shaping parameters act on a sounding note the way the original does (`envelopes.md`, "Live edits"), instead of being latched at the next note start.
6. Noise uses the two shared streams (the default anyway).
7. A Wave change switches the model on the original's wave clock, 21 to 27 ms after the write, and every write counts, also of the same value; a hit in between plays the old wave (`tone-common.md` 2.1). Normal mode switches after a fixed 26.7 ms or at the next hit.

Everything else is the same in both modes.

## Frame grid

Each channel keeps a 16-bit frame counter `n` (see "Per-channel counters" below for why there is one per channel). After every frame the counter is incremented, and then the task group for the new value runs:

| Condition on the new `n` | Task group | Used by |
|---|---|---|
| `n` odd | Fs/2 | noise envelope step, click excitation decay and sine oscillator, tone envelopes of the Fs/2 models |
| `n ≡ 2 (mod 4)` | Fs/4 | click pulse counter, level/pan smoothers, tone envelopes of the Fs/4 models |
| `n ≡ 8 (mod 16)` | Fs/16 | click chirp glide, tone oscillator helpers, then note starts |
| `n ≡ 16 (mod 32)` | Fs/32 | noise filter coefficient update, tone pitch refresh, punch, bend envelope |
| `n ≡ 128 (mod 256)` | Fs/256 | envelope renormalisation (noise and tone envelopes, bend) |

Which tone task runs at which rate is listed in `tone-common.md` section 1.

The conditions never overlap, so at most one group runs per boundary. A note start is applied at a boundary, after that boundary's task group, so it affects the next frame rendered.

Order inside each group (it matters where two tasks share state):

| Group | Order |
|---|---|
| Fs/2 | noise envelope ticks of all channels, each followed at once by its segment-end work (including the noise coefficient update); click pulse gate; click excitation decay; click chirp oscillators; then the tone models' Fs/2 tasks |
| Fs/4 | the 12 output gain smoothers; click pulse countdown; then the tone models' Fs/4 tasks |
| Fs/16 | click chirp glide; the tone models' Fs/16 tasks; then note starts and echo repeats |
| Fs/32 | noise gate countdown and noise coefficient update; then the tone bend decay, pitch refresh and punch |
| Fs/256 | bend renormalisation; the tone models' Fs/256 tasks; then noise envelope renormalisation |

The output gain smoothers run on the global counter; all other tasks on the channel counter.

### Per-channel counters (decision 8: sample-accurate note starts)

The original has one counter for the whole instrument and starts notes only at `n ≡ 8 (mod 16)` boundaries. That gives every hit the same internal timing relative to the sub-rate tasks. Starting notes at any frame without care would break that: for example the shortest click pulse (`click.md`, P9) would come out 2 to 5 samples long depending on where the note fell, a level difference of up to 4 dB.

Syd Drums therefore keeps one counter per channel, all starting at 0 together. When a note starts on channel `c` at a boundary, the channel's counter is moved to the nearest value with `n_c ≡ 8 (mod 16)` (add `delta = 8 - (n_c mod 16)`, which lies in -7..+8), the Fs/16 group runs for the new value, and then the voice starts. Task groups that the old counter value would have run at this boundary are skipped. For a sound that is still decaying this shifts its slow tasks by at most 8 frames (0.2 ms), which is inaudible, and every new hit gets exactly the original's internal timing.

In reference mode notes only start where all counters are already `≡ 8 (mod 16)`, so no counter ever moves and the result equals the original's single counter.

Global blocks that are not part of a voice (the noise generator, the output smoothers, the echo scheduler) use a separate global frame counter that is never moved.

## Signal flow of one channel

```
                    noise word w_c (noise.md)
                          |
                 noise envelope e_c (envelopes.md)
                          v
                   VCA: rnd(m_c * w_c)  (mantissa; 2^-sh applied in the tail)
                          v
         noise filter, 1 or 2 SVF sections (noise.md)      tone model (tone-*.md)
           input gain includes the Mix noise gain           output includes the Mix tone gain
                          |                                        |
                          +------------------ + -------------------+
                                              v
                                       x = (tone + noise) / 4
                                              v
                                 distortion (driv / Srr / rinG)
                                              v
                 click output of the previous frame ---> +        (click.md)
                                              v
                                   channel EQ (incl. fixed -12 dB)
                                              v
                                            y_c
                                              v
                      L = clip(8 * sum_c gL_c * y_c[n-1]),  R likewise
                      gL_c, gR_c = smoothed level x master x pan
```

The echo has no audio path: it re-triggers the channel (`echo.md`). The click bypasses the distortion and is not affected by Mix.

## Render order per frame

For every frame:

1. **Noise words.** Advance the generator one step, then form the channel noise words from the new state (`noise.md`).
2. **For each channel c = 1..6** (channels are independent within a frame; any order gives the same result):
   1. Noise: `rnd(m_c * w_c)` (envelope mantissa) into the noise filter with its current coefficients; the output tap shifted right by the envelope exponent gives `noise_c` (`noise.md`).
   2. Tone: `tone_c` from the tone model (`tone-common.md`).
   3. Tail: `x = (tone_c + noise_c) / 4`, distortion, plus the click output computed in the previous frame, then the EQ, giving `y_c` (`effects-and-output.md`).
   4. Click: run the per-frame click update; its output is used in the next frame (`click.md`).
3. **Output.** `L = clip(8 * sum gL_c * y_c)` and `R` likewise, using `y_c` of the previous frame and the current smoothed gains. Store this frame's `y_c` for the next frame. The engine latency from tail input to output word is 2 frames (one for the click, one for the output delay, which apply to different signals; see `effects-and-output.md`).
4. **Counters and tasks.** Increment the global counter and every channel counter; run the task group of each (frame grid above).
5. **Events.** Apply note starts and due echo repeats that belong at this boundary (`voice.md`, `echo.md`).

The six per-channel stereo outputs (multi-out) are taken at step 3 from the same `gL_c * y_c` products (`effects-and-output.md`).

## Where the tone models plug in

The tone files are written separately. This part of the spec relies on them for:

- `tone_c`: the tone model output in the same scale as `noise_c`, with the Mix tone gain already applied (`tone-common.md`).
- The tone amplitude envelope (Tone Decay, Tone Decay Type E/L, Tone Dec Lo) and its fast release on a mute group choke.
- The pitch index, the chromatic note offset, bend, punch and timbre, and the velocity terms `v/2` and `v^4` (`voice.md` lists all velocity terms in one table).
- What happens to a sounding tone on retrigger (phase continuity) and the per-hit random variation (decision 10).

## Remaining gaps (all files)

Everything not listed here is exact against the original's logic as recorded in the reference emulator. The earlier list of 20 engine gaps is closed: the time tables, cutoff table, velocity curves, echo feedback, distortion and EQ tables are exact formulas (or a fitted function plus corrections for the design-data tables), and the word-level arithmetic of the noise path, envelopes, click, echo and tail is specified.

| # | Where | Gap | Why it is still open |
|---|---|---|---|
| 1 | all | Low bits of a mixed signed/unsigned multiply into the accumulator, and the fractional divide rounding | Taken from the chip maker's documentation; matches the reference emulator, never measured on hardware. At most 1 LSB per operation |
| 2 | noise.md | State of noise filter section 2 for the one-section types (the original feeds it an unrelated memory word) | Not reproducible; only affects the first moments after switching to a two-section type on a sounding channel |
| 3 | noise.md | Channels 2/4/6 noise word as `hi XOR lo` | Rests on one reading of an instruction's operand order, confirmed only in emulation |
| 4 | envelopes.md | (closed) Live edits of hit-shaping parameters on a sounding note | Checked against the reference emulator in December 2026; switching Dec Lo OFF turned out not to rebuild anything |
| 5 | tone-tbridge-ring.md | t1 sweep starts at 3x or 2x the pitch | Depends on gap 1 (whether the unsigned multiply into the accumulator is shifted in fractional mode); the only place where that detail is audible. The spec follows the documented behaviour (3x) |
| 6 | tone-common.md, tone-partials.md | (closed) Timbre Decay factor `q(td)` | Fitted piecewise polynomial plus one-step corrections, exact (December 2026) |
| 7 | tone-cymbal.md | (closed) C1/C2 resonator coefficient pairs | Degree-5 fits plus one-step corrections, exact (December 2026) |
| 8 | tone-analog.md | A3..A6 edge correction at phase increments 16 and 32 | The reciprocal overflows there and the hardware divide result for that case is undocumented |
| 9 | tone-common.md, tone-partials.md, tone-analog.md, tone-tbridge-ring.md, tone-cymbal.md | A word shifted by a count of 16 (a hit into a fully decayed channel, the bend re-arm) | The spec follows the chip maker's instruction reference: a count of 16 clears the word (sign fill for the arithmetic shift). One line of that reference is not consistent with this, and it was never measured on hardware. The other reading (count wraps to 0) would give no random variation and a phantom old level on such hits |
