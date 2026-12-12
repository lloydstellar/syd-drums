# Noise envelope

The noise envelope `e` of a channel drives two things only: the noise VCA and the noise filter cutoff (`noise.md`). The tone amplitude envelope (Tone Decay, Tone Decay Type E/L, Tone Dec Lo) belongs to the tone models and is described in `tone-common.md`.

Conventions are in `README.md`. In this file `v` is the hit velocity after the velocity curve, as a real number 0..1 (Q15 / 32768; `voice.md`), and a **tick** is one step of the Fs/2 task group (F2 = 19,042.97 Hz, 52.5 us).

## 1. Representation and timing

- Functionally `e` is a real number in 0..1. It is updated once per tick and held for the two frames in between.
- The original keeps `e` as a 16-bit mantissa with an exponent of up to 16, renormalised in the Fs/256 task group (149 Hz), so that long exponential decays keep their resolution down to about -186 dB. The value is `e = V / 2^31 * 2^-sh`. The word-level rules for this representation are gap 2 below.
- Every segment end (attack reaching its target, a hold ending, a cycle reaching 0) also triggers a recompute of the noise filter cutoff (`noise.md`, 5.4).

## 2. Time tables, as formulas

All envelope times derive from one master decay time per Decay value `d = 0..50`, expressed in ticks:

```
T_dec(d)  = 0.0353649 * 1.1146293^d - 0.0333705  seconds        (fit, max error 0.15 %)
DT[d]     = T_dec(d) * F2                                        master decay length in ticks
XI[d]     = round(0.21509 * DT[d])                               exponential decay index, 0..32768
GS[d]     = round(DT[d] / 16)                                    gate hold, in Fs/32 steps
LS[d]     = 2^32 / DT[d]                                         linear slope (within 0.3 %)
```

`T_dec` is 2.0 ms at d = 0, 71 ms at 10, 0.28 s at 20, 0.50 s at 25, 0.88 s at 30, 2.68 s at 40, 8.0 s at 50.

Attack time for Attack `a = 1..50`:

```
T_att(a) = 0.0201995 * 1.0964782^a - 0.0199495  seconds          (fit, within 9 us)
T_att(0) = 2.2 ticks = 0.12 ms
```

That is 2.2 ms at a = 1, 31 ms at 10, 0.18 s at 25, 0.78 s at 40, 2.0 s at 50. Per tick the value rises by `(target - start) * AS[a] / 2^31`, with `AS[a] = 2^31 / (T_att(a) * F2)`.

Exponential decay coefficients, a table of 1025 entries:

```
K[0] = 3500
K[i] = round(65536 * (1 - exp(-4.1447 / (152.48 * i))))         i = 1..1024 (max error 4 LSB)
```

`K[i] = 2` from `i = 721` on. 4.1447 = ln(10^(36/20)): the coefficient is designed so the envelope falls 36 dB in about `152.48 * i` ticks.

Cycle period for the LFO and clap modes, Rate `a = 0..50`:

```
f_LFO(a) = 17.6169 * 1.0500797^a - 2.60869  Hz                   (fit, max error 0.34 %)
P(a)     = F2 / f_LFO(a), an integer number of ticks             1269 at a = 0 ... 333 at 25 ... 95 at 50
r(a)     = 2^31 / P(a)                                           ramp slope (within 0.4 %)
```

## 3. Trigger, attack and velocity

On every trigger (a note start or an echo repeat, `voice.md` and `echo.md`):

- **Target.** If the envelope is in silence or in a decay: `target = v` when `v > e`, otherwise `target = e + v/4`, clipped at 1.0. If an attack is running: `target = v`. The envelope always starts from its current value; it is never reset to 0.
- **Running peak** (used by the LFO and clap cycles): `peak = v` when `v > peak`, otherwise `peak + v/4`, clipped at 1.0.
- **Echo repeats** behave like a new trigger, except that a repeat arriving while the attack is still running is ignored by the envelope (the other parts of the voice still trigger).

**Atk Mode Ad.** The attack is a straight line from the current value to the target. Its duration is `T_att(a)` whatever the distance. The segment ends on the first tick that reaches or passes the target; the value is then set exactly to the target and the decay starts from that peak `p`.

## 4. Decay (Atk Mode Ad)

The Decay Type selects one of three shapes. In each, the "Decay value" is the Dec Lo crossfade of Decay and Dec Lo (section 5).

**E (exponential).** Per tick `e <- e * (1 - k / 65536)` with `k = K[floor(X / 32)]`, where `X` is the crossfaded exponential index `XI`. The decay falls 36 dB in about `152.5 * i` ticks, close to `T_dec(d)` up to d = 30. For longer decays the integer coefficient makes the decay shorter than nominal: measured -36 dB times are 4.1 ms (d = 0), 71 ms (10), 0.49 s (25), 2.85 s (40, nominal 2.68 s), 7.13 s (50, nominal 8.0 s). -60 dB comes at 1.667 times the -36 dB time. It never reaches exactly 0.

**L (linear).** A straight line from `p` to 0 in `DT` ticks: the value drops by `p * LS / 2^32` per tick, using the crossfaded slope. At 0 the envelope stops.

**G (gated).** The value holds at `p` for `GS` steps of the Fs/32 group (0.84 ms each, so about `T_dec`), counted from the end of the attack, using the crossfaded hold. Then it releases exponentially by `e <- e * (1 - 1/16)` per tick (time constant 0.81 ms, -60 dB after about 5.6 ms).

There is no note-off. MIDI note-off is ignored; "gate" only refers to the G decay type.

## 5. Dec Lo (low-velocity decay)

```
x  = max(0, v - 0.25)                    Q15: max(0, v - 8192)
w1 = min(1, x * 4/3)                     Q15: sat16(rnd(2 * (x * 21845)))     21845 / 32768 = 2/3
w  = w1^2                                Q15: qsq(w1)
```

`w` is the weight of Decay and `1 - w` the weight of Dec Lo. With Dec Lo OFF, `w = 1`. At `v <= 0.25` Dec Lo replaces Decay completely; at `v = 1` Decay applies alone.

The crossfade is applied to the table values, not to the curves:

| Decay type / mode | Crossfaded quantity |
|---|---|
| E | the exponential index `XI` (before the `K` lookup) |
| L | the slope `LS` |
| G | the hold `GS` |
| LFO and CLP | the cycle count `n`, the per-cycle peak decay and the linear peak step (section 6) |

Dec Lo uses the same decay type as Decay. Stored Dec Lo values: 0 = OFF, `n = 1..51` means display value `n - 1` and table index `n - 1`.

## 6. LFO1..3 and CLP1..9

In these modes the Attack knob is a Rate and selects the cycle period `P(a)` (15.0 Hz to 200 Hz). The envelope runs in cycles; each new cycle starts when the previous one reaches 0. Shapes, relative to the cycle peak `p_k`:

| Mode | Rise | Fall | Measured cycle length |
|---|---|---|---|
| LFO1 (saw down) | 4 ticks (0.21 ms) | linear to 0 in `P` | about `P + 6` ticks |
| LFO2 (saw up) | linear in `P` | 32 ticks (1.7 ms) | about `P + 34` ticks |
| LFO3 (triangle) | linear in `P/2` | linear in `P/2` | about `P + 2` ticks |
| CLP1..9 | 4 ticks | linear to 0 in `P` | about `P + 6` ticks |

The extra ticks come from the segment-end detection (a segment ends on the first tick that reaches or passes its goal). Ramps use the slope `r(a)` scaled by the cycle peak.

With `T` = the crossfaded master decay time (`T_dec` of Decay and Dec Lo, section 5) and `n = floor(T / P)`:

| Mode + type | Behaviour |
|---|---|
| LFO, E | each peak is the previous one times `exp(-4.1447 / n)`, so -36 dB after `T`; keeps cycling until the peak rounds to 0 |
| LFO, L | each peak drops by `p0 * floor(32767 * P / T) / 32768` (`p0` = first peak), a linear decline to 0 in about `n` cycles |
| LFO, G | `n + 1` cycles at constant peak, then stops |
| CLP, E | `n + 1` saw cycles, peak factor `exp(-4.1447 / (3 n'))` per cycle with `n' = floor(3 T / P)`, so -12 dB over the burst |
| CLP, L | `n + 1` cycles, the peak drops by `p0 * floor(32767 * P / T) / 65536` per cycle (about -6 dB over the burst) |
| CLP, G | `n + 1` cycles at constant peak |

For E types `n` is at least 1. For L and G, `T < P` gives `n = 0`: one cycle, then the tail (CLP) or the end (LFO).

**Clap tail ("reverb phase").** In CLP modes the fall of the last cycle is exponential instead of linear: `e <- e * (1 - k / 65536)` per tick with

| Mode | CLP1 | CLP2 | CLP3 | CLP4 | CLP5 | CLP6 | CLP7 | CLP8 | CLP9 |
|---|---|---|---|---|---|---|---|---|---|
| k | 198 | 119 | 81 | 59 | 44 | 34 | 26 | 20 | 16 |
| time constant (ms) | 17.4 | 28.9 | 42.5 | 58.3 | 78.2 | 101 | 132 | 172 | 215 |

The tail does not depend on velocity, Decay or Dec Lo.

Worked example (Rate 25, Decay 20): `P = 333` ticks (17.5 ms), `T = 0.277 s`, `n = 15`, so 16 peaks. LFO-E peaks fall by a factor 0.759 per cycle; CLP-E peaks by 0.912 per cycle.

## 7. Choke release (mute group)

When a channel is choked by another member of its mute group (`voice.md`), its noise envelope switches to a fast release: per tick `e <- e - e/64 - 1/256` (of full scale), stopping at 0. From full level this takes about 103 ticks (5.4 ms). At the same moment the noise filter states of that channel are cleared. A new trigger on the choked channel starts normally from the current value.

## 8. Live edits

In normal mode the hit-shaping parameters (Attack/Rate, Atk Mode, Decay, Decay Type, Dec Lo, Filter Env) are latched at each trigger, so turning a knob affects the next hit (`parameters.md`, column "Read").

In reference mode the original's behaviour applies: turning an envelope knob while a note sounds recomputes the note's values with the velocity weights of the last trigger. In Ad mode during the attack, the attack slope jumps to the speed it would have for a full-scale distance; during the decay the new rate applies at once, relative to the note's target; a running G hold restarts with the new time. In LFO and CLP modes the cycle counter is reloaded. This behaviour was read from the original's logic but has not yet been run in the reference emulator.

## 9. Behaviours to keep

- Retriggering never restarts the attack from 0. A fast retrigger at lower velocity adds `v/4` to the current level, clipped at 1.0.
- The envelope peak equals the velocity, so noise level and filter sweep depth are linear in velocity; Dec Lo adds its crossfade on top.
- An echo repeat during a running attack does not touch the envelope.

## Exactness gaps

1. **Time tables are fits.** `T_dec` (max error 0.15 %, so `DT` may be off by up to 0.15 % of its value), the attack step `AS` (within 9 us of duration), `K` (max error 4 LSB) and `P(a)` (0.34 %). `XI`, `GS` and `LS` are derived from `DT` with stated rounding but inherit its error. Needed: exact integer rules or confirmed integer values.
2. **Envelope word format.** The mantissa/exponent representation, the renormalisation rule at Fs/256, the rounding of each multiply in the E decay and of the attack and linear steps are not specified at word level.
3. **Dec Lo crossfade.** The weight `w` is exact as written (with the doubling assumed to happen before rounding); the integer form of `w * A + (1 - w) * B` on the table values is not known.
4. **LFO and CLP peak decay.** `exp(-4.1447/n)`, `exp(-4.1447/(3n'))` and the linear steps are given as real numbers; the integer forms and the exact segment-end rules behind the "+6 / +34 / +2 tick" cycle lengths are not specified.
5. **Choke release rate.** The two source notes disagree: one gives an exponential part of 1/16 per tick, the other 1/64 per tick with a measured 5.4 ms fade. This file uses 1/64, which is consistent with the 5.4 ms figure. Confirm against the reference.
6. **Live edits** (section 8, reference mode only) are not yet verified in the emulator.
