# Click

The click is the first transient of a hit. It has its own small generator per channel, is added after the distortion and before the EQ, and is independent of Mix. Conventions (Q15, `qmul`, frame grid, task groups) are in `README.md`.

## 1. Parameters

- **Click Type** `t = 0..35`: n1..n9 (0..8), P1..P9 (9..17), PH1..PH9 (18..26), C1..C9 (27..35).
- **Click Level** `L = 0..50`.

Three gates follow from the type:

| Gate | Types | Excitation |
|---|---|---|
| A | `t <= 8` (n1..n9) | decaying white-noise burst |
| B | `9 <= t <= 26` (P1..P9, PH1..PH9) | rectangular pulse of fixed length |
| C | `t >= 27` (C1..C9) | two sines gliding down to 100 Hz, with a decaying amplitude |

## 2. Structure

```
excitation x = P + e_s * osc + e_n * noise          (only the gated parts are non-zero)
one-pole filter: y = b1 * x[n-1] + b0 * x[n] + a1 * y[n-1]
channel tail: + y of the previous frame, after distortion, before EQ
```

`noise` is the channel's noise word from `noise.md` (the same word as the noise path in that frame, so the click follows the shared-stream and independent-noise settings too).

### 2.1 Per-type settings

Each type has these settings (the design parameters of the type):

| Setting | Meaning |
|---|---|
| `TL` | type level, Q15 (0.5 for C types, see 2.3) |
| `N0, N1` | filter numerator for the new and the previous input, before level scaling |
| `a1` | filter pole, Q15 |
| `KD` | excitation decay factor per Fs/2 tick, Q15 (close to 1.0, so it is held as `-KD` in the range -32768..0) |
| `N` | pulse counter start value (gate B) |
| `base, d1, d2` | chirp phase increments (gate C), in units of 1/65536 cycle per Fs/2 tick |
| `KS` | chirp glide factor per Fs/16 tick, Q15 |

### 2.2 Level

```
lin(L) = (L == 50) ? 32767 : 655 * L                 Q15
lvl    = qmul(qsq(lin), TL[t])
b1     = qmul(N1[t], lvl)
b0     = qmul(N0[t], lvl)
```

So the click amplitude is proportional to `L^2` and, through the excitation, to `v^2`.

## 3. State

Per channel: `e_s, e_n, x, y, P, cnt, env, inc_a, inc_b, ph_a, ph_b, osc`. All are 0 when the engine is created and none is reset by preset loads.

## 4. Note start

With velocity `v` (Q15, after the velocity curve; `voice.md`):

```
v2    = qsq(v)
e_s   = min(e_s + (gate C ? v2 : 0), 32767)
e_n   = min(e_n + (gate A ? v2 : 0), 32767)
P     = gate B ? floor(v2 / 2) : 0
cnt   = N[t]
env   = 32767
inc_a = base + d1 * env          (d1 * env as a Q15 product: round(d1 * env / 32768))
inc_b = inc_a + d2 * env
ph_a  = ph_b = 0
osc   = 0
```

The excitation amounts add up on a fast retrigger (capped), the pulse is restarted, the chirp restarts from its start frequencies, and the filter state `x, y` is kept.

## 5. Every frame

Before the frame's task group (`README.md`, render order step 2.4):

```
x_new = sat16(P + rnd(e_s * osc) + rnd(e_n * noise))
y     = sat16(rnd(b1 * x + b0 * x_new + a1 * y))
x     = x_new
```

The `y` computed here is added to the channel tail in the **next** frame.

## 6. Task groups

**Fs/2** (`n` odd):

```
if cnt is even: P = 0
e_s = floor(e_s * k)          k = -KD[t] / 32768 (same k for e_s and e_n)
e_n = floor(e_n * k)
osc = round((S(ph_a) + S(ph_b)) / 2)        S = sine table, using the phases before the increment
ph_a = (ph_a + inc_a) mod 65536
ph_b = (ph_b + inc_b) mod 65536
```

`S(ph)` is a 2048-entry sine table indexed by `ph >> 5` (no interpolation). It is assumed to be the shared sine table of `tone-common.md` section 13, proposed there as `round(32767 * sin(2 pi i / 2048))` (gap 2).

**Fs/4** (`n ≡ 2 mod 4`): `cnt = max(cnt - 2, 0)`.

**Fs/16** (`n ≡ 8 mod 16`, before any note start at that boundary): `env = floor(env * KS[t] / 32768)`, then recompute `inc_a`, `inc_b` as in section 4 with the new `env`.

The glide is therefore stepped at 2,380 Hz.

### 6.1 Pulse length

With the note starting at an `n ≡ 8 (mod 16)` boundary (always true, see `README.md`, per-channel counters), an odd `N` gives a pulse of exactly `2N + 1` frames and an even `N` a pulse of 1 frame. The P lengths 39, 31, 27, 23, 19, 15, 11, 7 and 3 frames therefore correspond to `N` = 19, 15, 13, 11, 9, 7, 5, 3 and 1.

## 7. The 36 types

What is known about each type's design. Frequencies are corner frequencies of the one-pole filter.

| Types | Gate | Filter | Excitation details |
|---|---|---|---|
| n1, n2, n3 | A | low-pass at 1100, 2200, 3300 Hz | noise burst, time constant between 2.7 and 5.4 ms (per type: gap 1) |
| n4 | A | flat | noise burst |
| n5, n6, n7, n8 | A | high-pass at 440, 1100, 2250, 8500 Hz | noise burst |
| n9 | A | high shelf | noise burst |
| P1..P9 | B | flat | pulse of 39, 31, 27, 23, 19, 15, 11, 7, 3 frames (`N` = 19, 15, 13, 11, 9, 7, 5, 3, 1), height `v^2 / 2` |
| PH1..PH9 | B | high-pass at `551 + 55.5 * (i - 1)` Hz for PH`i` (551 to 995 Hz) | same pulses as P`i` |
| C1..C9 | C | flat (assumed) | two sines starting at (500, 1500) Hz for C1 up to (6000, 7500) Hz for C9, both gliding exponentially to 100 Hz with a time constant from 4.3 ms (C1) to 1.7 ms (C9); amplitude time constant from 13.4 ms (C1) to 6.7 ms (C9); type level 0.5 (6 dB down) |

### 7.1 Design rules that regenerate the settings

- **Low-pass pole**: `a1 = round(32768 * exp(-2 pi fc / Fs))`. This is exact for n1..n3: 27330 (1100 Hz), 22794 (2200 Hz), 19011 (3300 Hz).
- **High-pass numerators** are normalised to unity gain at Nyquist. The proposed design is the same pole rule and `N0 = -N1 = (1 + a1/32768) / 2` (Q15), which gives a zero at DC and gain 1 at Nyquist. Unconfirmed (gap 1).
- **Decay factors** from a time constant `tau` and the tick rate of the task group: `KD = round(32768 * exp(-1 / (F2 * tau)))` for the excitation (Fs/2), `KS = round(32768 * exp(-16 / (Fs * tau)))` for the glide (Fs/16). The tau values in the table above are measured from the original; the per-type values in between are gap 1.
- **Chirp increments**: `inc = f * 65536 / F2`, where `F2 = Fs/2` is the oscillator's update rate. At `env = 0` both oscillators sit at `base`, so `base` corresponds to 100 Hz; `d1` sets the start of the lower sine and `d2` the spacing to the upper one.
- **Pulse counter**: `N = (length - 1) / 2` (section 6.1).

## 8. Behaviour to keep

- Click amplitude follows `v^2` and `L^2`. C types are 6 dB down.
- The click is added after the distortion and before the EQ, with a one-frame delay, and is not scaled by Mix. Its scale relative to the tone and noise: it is added to the tail after the `/4` of `(tone + noise) / 4`, so it enters at four times the scale of tone and noise (`effects-and-output.md`).
- A mute group choke does not cut the click of the choked channel.
- Retriggers add excitation (capped at full scale) and keep the filter state.

## Exactness gaps

1. **Per-type settings.** The integer values `TL, N0, N1, a1, KD, N, base, d1, d2, KS` are only partly known: exact for the n1..n3 poles and for `N` of the pulse types; the rest is known as corner frequencies, start frequencies and ranges of time constants. These are design parameters, so they can be given in this spec as numbers once confirmed from the research side. Open per type: noise-burst time constant (n1..n9), filter numerators of every type, the high-shelf design of n9, `TL` of the non-C types (assumed 1.0 = 32767), start frequencies of C2..C8 and the glide and amplitude time constants of C2..C8.
2. **Sine table.** 2048 entries; amplitude `A` and rounding not specified.
3. **Rounding of `d1 * env` and `d2 * env`** and of the excitation products in section 5 are assumed to be Q15 products with convergent rounding.
