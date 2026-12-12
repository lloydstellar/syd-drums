# Click

The click is the first transient of a hit. It has its own small generator per channel, is added after the distortion and before the EQ, and is independent of Mix. Conventions (Q15, `rnd`, `qmul`, frame grid, task groups) are in `README.md`; `P(a, b) = 2ab` is the fractional product as an accumulator value (`noise.md`).

## 1. Parameters

- **Click Type** `t = 0..35`: n1..n9 (0..8), P1..P9 (9..17), PH1..PH9 (18..26), C1..C9 (27..35).
- **Click Level** `L = 0..50`.

Three gates follow from the type. A gate is a word that is 32767 for the types it belongs to and 0 otherwise:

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

| Setting | Meaning |
|---|---|
| `TL` | type level, Q15 |
| `N0, N1` | filter numerator for the new and the previous input, before level scaling |
| `a1` | filter pole, Q15 |
| `KD` | excitation decay factor per Fs/2 tick, Q15 |
| `N` | pulse counter start value (gate B) |
| `base, d1, d2` | chirp phase increments (gate C), in units of 1/65536 cycle per Fs/2 tick |
| `KS` | chirp glide factor per Fs/16 tick, Q15 |

The values for all 36 types are in section 7.

### 2.2 Level

```
lin(L) = (L == 50) ? 32767 : 655 * L
lvl    = qmul(qsq(lin), TL[t])
b1     = qmul(N1[t], lvl)
b0     = qmul(N0[t], lvl)
a1     = a1[t]                       (not scaled)
```

These are recomputed whenever Click Type or Click Level changes. The click amplitude is proportional to `L^2` and, through the excitation, to `v^2`.

## 3. State

Per channel: `e_s, e_n, x, y, P, cnt, env, inc_a, inc_b, ph_a, ph_b, osc`. All are 0 when the engine is created and none is reset by preset loads.

## 4. Note start

With velocity `v` (Q15, after the velocity curve; `voice.md`) and the gates `gA, gB, gC` of the current type:

```
v2    = qsq(v)
e_s   = sat16(e_s + qmul(v2, gC))
e_n   = sat16(e_n + qmul(v2, gA))
P     = sat16(rnd( P(v2, gB) >> 1 ))         = round(v2 * 32767 / 65536) for gate B, else 0
cnt   = N[t]
env   = 32767
inc_a = sat16(rnd( base * 2^16 + P(env, d1) ))
inc_b = sat16(rnd( base * 2^16 + P(env, d1) + P(env, d2) ))
ph_a  = ph_b = 0
osc   = 0
```

`inc_b` is one accumulator sum (it does not reuse the rounded `inc_a`). The excitation amounts add up on a fast retrigger (capped), the pulse is restarted (replaced, not added), the chirp restarts from its start frequencies, and the filter state `x, y` is kept.

## 5. Every frame

After the channel tails and the output sum of the frame, before the EQ (`README.md`, render order):

```
x_new = sat16(rnd( P * 2^16 + P(e_s, osc) + P(e_n, noise) ))
y     = sat16(rnd( P(b1, x) + P(b0, x_new) + P(a1, y) ))
x     = x_new
```

The `y` computed here is added to the channel tail in the **next** frame.

## 6. Task groups

**Fs/2** (`n` odd), in this order:

```
if cnt is even: P = 0
e_s = floor(e_s * KD[t] / 32768)
e_n = floor(e_n * KD[t] / 32768)
osc = sat16(rnd( (S(ph_a >> 5) + S(ph_b >> 5)) * 2^15 ))     = round((S_a + S_b) / 2), half to even
ph_a = (ph_a + inc_a) mod 65536
ph_b = (ph_b + inc_b) mod 65536
```

`S` is the shared 2048-point sine table (`tone-common.md`, section 13), indexed by the phase before the increment, without interpolation. For the P and PH types `KD = 0`, so any excitation left from an earlier n or C type is cleared at the next tick.

**Fs/4** (`n ≡ 2 mod 4`): `cnt = max(cnt - 2, 0)`.

**Fs/16** (`n ≡ 8 mod 16`, before any note start at that boundary): `env = floor(env * KS[t] / 32768)`, then recompute `inc_a`, `inc_b` as in section 4 with the new `env`. The glide is therefore stepped at 2,380 Hz.

### 6.1 Pulse length

With the note starting at an `n ≡ 8 (mod 16)` boundary (always true, see `README.md`, per-channel counters), an odd `N` gives a pulse of exactly `2N + 1` frames. The P lengths 39, 31, 27, 23, 19, 15, 11, 7 and 3 frames correspond to `N` = 19, 15, 13, 11, 9, 7, 5, 3 and 1.

## 7. The 36 types

These are design parameters of the original (sound design choices, not code). Where a rule regenerates them it is given; otherwise the numbers are stated directly. All values below reproduce the original exactly.

### 7.1 n1..n9 (gate A)

| Type | n1 | n2 | n3 | n4 | n5 | n6 | n7 | n8 | n9 |
|---|---|---|---|---|---|---|---|---|---|
| `TL` | 32767 | 27648 | 26624 | 25600 | 24576 | 26624 | 28672 | 30720 | 32767 |
| `KD` | 32448 | 32384 | 32320 | 32224 | 32128 | 32224 | 32320 | 32384 | 32448 |
| filter | low-pass 1100 Hz | low-pass 2200 Hz | low-pass 3300 Hz | flat | high-pass | high-pass | high-pass | high-pass | high shelf |
| `a1` | 27330 | 22794 | 19011 | 0 | 30472 | 27302 | 22607 | 8053 | -4016 |

- Low-pass (n1..n3): `a1 = round(32768 * exp(-2 pi fc / Fs))` for `fc` = 1100, 2200, 3300 Hz, `N1 = 32768 - a1`, `N0 = 0` (unity gain at DC).
- Flat (n4): `N0 = 32767`, `N1 = 0`, `a1 = 0`.
- High-pass and shelf (n5..n9): `N0 = b`, `N1 = -b` with `b = (32769 + a1) >> 1` (a zero at DC, unity gain at Nyquist). The poles correspond to 440, 1106, 2250 and 8507 Hz for n5..n8; n9 has a negative pole, which makes it a high shelf.
- Burst time constants (`KD` per tick): 5.35, 4.46, 3.82, 3.14, 2.66, 3.14, 3.82, 4.46, 5.35 ms.
- `N = 0`, `KS = 0`, `base = d1 = d2 = 0`.

### 7.2 P1..P9 and PH1..PH9 (gate B)

| i | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| `N` (P`i` and PH`i`) | 19 | 15 | 13 | 11 | 9 | 7 | 5 | 3 | 1 |
| pulse length (frames) | 39 | 31 | 27 | 23 | 19 | 15 | 11 | 7 | 3 |
| PH`i` `a1` | 29922 | 29650 | 29381 | 29114 | 28849 | 28586 | 28326 | 28067 | 27810 |
| PH`i` corner (Hz) | 551 | 606 | 661 | 717 | 772 | 828 | 883 | 939 | 994 |

- `TL = 32767`, `KD = 0`, `KS = 0`, no chirp.
- P`i`: flat filter (`N0 = 32767`, `N1 = 0`, `a1 = 0`). Pulse height `v^2 / 2`, the same peak for all nine.
- PH`i`: high-pass `N0 = b`, `N1 = -b`, `b = (32769 + a1) >> 1`, except PH8, where `b = 30417` (one lower than the rule). The output is a positive spike, a small undershoot at the trailing edge and an exponential return.

### 7.3 C1..C9 (gate C)

| i | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| `KD` = `32640 - 16 (i - 1)` | 32640 | 32624 | 32608 | 32592 | 32576 | 32560 | 32544 | 32528 | 32512 |
| `KS` = `29696 - 512 (i - 1)` | 29696 | 29184 | 28672 | 28160 | 27648 | 27136 | 26624 | 26112 | 25600 |
| `d1` | 1377 | (2117) | 2856 | (4233) | 5610 | (8174) | 10737 | (15521) | 20305 |
| `d2` | 3441 | (3992) | 4543 | (5102) | 5661 | (5997) | 6332 | (5747) | 5162 |
| start `f_a` / `f_b` (Hz) | 500 / 1500 | 715 / 1875 | 930 / 2250 | 1330 / 2812 | 1730 / 3375 | 2475 / 4218 | 3220 / 5060 | 4610 / 6280 | 6000 / 7500 |

- `TL = 16384` (6 dB down), flat filter, `N = 0`, `base = 344` (99.96 Hz at `env = 0`).
- `d1`, `d2` are design values for C1, C3, C5, C7, C9. The even types are the midpoints, rounded up: `d(i) = (d(i - 1) + d(i + 1) + 1) >> 1` (the values in brackets).
- Frequencies: `f = inc * F2 / 65536`. At the start `inc_a = base + d1`, `inc_b = base + d1 + d2`; both glide to `base` with the factor `KS/32768` per Fs/16 tick (time constants 4.27 ms for C1 to 1.70 ms for C9). The amplitude falls by `KD/32768` per Fs/2 tick (13.4 ms for C1 to 6.7 ms for C9).

## 8. Behaviour to keep

- Click amplitude follows `v^2` and `L^2`. C types are 6 dB down.
- The click is added after the distortion and before the EQ, with a one-frame delay, and is not scaled by Mix. It is added to the tail after the `/4` of `(tone + noise) / 4`, so it enters at four times the scale of tone and noise (`effects-and-output.md`).
- A mute group choke does not cut the click of the choked channel.
- Retriggers add excitation (capped at full scale) and keep the filter state.

## 9. Remaining gaps

None known. The per-type values, the rounding of every product and the order of the task-group steps are exact against the original's logic; the sine table is defined in `tone-common.md` section 13.
