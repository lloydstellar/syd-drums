# Noise source and noise filter

Conventions (Q15, `rnd`, `qmul`, frame grid) are in `README.md`. The noise envelope that drives the VCA and the cutoff modulation is in `envelopes.md`.

In this file `P(a, b)` is the fractional product of two 16-bit words as an accumulator value (`2ab`, so that `P(a, b) / 2^16` is the Q15 value of `a * b`). All accumulator sums saturate at the 40-bit limits, and every value stored to a 16-bit state is `sat16(rnd(.))` unless stated otherwise.

## 1. Signal flow

```
noise generator (one per instrument, one step per frame)
  -> channel noise word w_c        channels 1/3/5 and 2/4/6 share a stream (default)
  -> VCA: rnd(m_c * w_c)           m_c = noise envelope mantissa (envelopes.md, section 1)
  -> 1 or 2 identical filter sections, chosen by Filter Type
     input gain G includes the Mix noise gain
  -> output tap, shifted right by the envelope exponent sh_c in the tail
  -> noise_c, added to the tone in the tail: (tone + noise) / 4
noise envelope e_c also moves the filter cutoff (Filter Env)
```

There is no key tracking: the cutoff never follows pitch or note number.

The envelope value is `e = m * 2^-sh / 32768` (mantissa `m`, exponent `sh`, `envelopes.md`). The VCA multiplies by the mantissa only; the factor `2^-sh` is applied where the filter output enters the tail. Because the filter is linear and its states are rescaled whenever `sh` changes (`envelopes.md`, section 9), this is exactly "VCA, then filter", with up to 16 extra bits of headroom during long decays.

## 2. Noise generator

### 2.1 Shared streams (default, as the original)

One 32-bit linear congruential generator for the whole instrument:

```
s <- (196314165 * s + 907633515) mod 2^32        once per frame
```

Channel words, read as signed Q15 (uniform white noise in [-1, 1)):

| Channels (1-based) | Word |
|---|---|
| 1, 3, 5 | `w = hi16(s)` |
| 2, 4, 6 | `w = hi16(s) XOR lo16(s)` |

The generator steps at the start of each frame and the words are formed from the new state (`README.md`, render order step 1). The same channel word also feeds the click generator's noise bursts (`click.md`).

Consequences that must be kept: channels 1, 3 and 5 produce the identical noise sample stream, and so do 2, 4 and 6. Two channels of the same group triggered together with the same noise settings add up coherently (+6 dB, not +3 dB) and stay mono when panned apart.

The generator state is 0 when the engine is created and is never reset afterwards (not by notes, not by preset loads). The original's absolute noise phase depends on the time since power-on and cannot be reproduced; for the comparison with the reference, the test sets the generator state to the reference's state at the start of the test. The engine API must allow that.

### 2.2 Independent noise per channel (global option, decision 8)

With the global option **Independent noise per channel** on, each channel `c` has its own generator with the same recurrence, seeded at engine creation with

```
s_c = (c * 2654435769) mod 2^32        c = 1..6
```

and every channel uses `w = hi16(s_c)`. All six generators step once per frame. The click of channel `c` uses the same word as its noise path, as with shared streams. Switching the option while playing takes effect from the next frame; the generators are not reseeded.

This option is not part of the original and has no reference to match.

## 3. VCA

`x = rnd(m_c * w_c)`: the noise word times the envelope mantissa, rounded and saturated to Q15. The mantissa changes at F2 (every second frame, `envelopes.md`) and at renormalisation steps, and is held in between. Velocity is already inside the envelope (its peak equals the velocity), so noise level and filter sweep depth are linear in velocity.

## 4. Filter section

### 4.1 Response

Each section is the bilinear transform of the analog state-variable prototype `1 / (s^2 + 2R s + 1)`, prewarped with `g = tan(pi * fc / Fs)`:

```
A(z) = (1 + 2Rg + g^2) + (2g^2 - 2) z^-1 + (1 - 2Rg + g^2) z^-2
H_LP = g^2 (1 + z^-1)^2 / A
H_BP = g (1 - z^-2) / A
H_HP = (1 - z^-1)^2 / A
D    = sqrt(1 + 2Rg + g^2)
```

### 4.2 Structure

The section is a Chamberlin state-variable filter fed through a short FIR with zeros at Nyquist. With frequency coefficient `F = 2g/D` and damping `q = 2R/D`:

```
lp <- lp + F * bp          (uses bp from the previous step)
hp <- u - lp - q * bp      (uses the new lp and the previous bp)
bp <- bp + F * hp
```

This has the same poles as the bilinear section (its denominator is `A(z) / D^2`). The FIR, the input gain `G` and the output tap per type:

| Type | Sections | FIR in front of each section, `u =` | Output tap | One section's response | Section 2 input |
|---|---|---|---|---|---|
| LP12 | 1 | `G (x + 2 x[n-1] + x[n-2])` | lp | `4 G z^-1 H_LP` | |
| LP24 | 2 | same | lp | `4 G z^-1 H_LP`, twice | lp of section 1 |
| bP6 | 1 | `G (x + x[n-1])` | bp | `2 D G H_BP` | |
| BP12 | 2 | same | bp | `2 D G H_BP`, twice | bp of section 1 |
| HP12 | 1 | `G x` | hp | `D^2 G H_HP` | |
| HP24 | 2 | same | hp | `D^2 G H_HP`, twice | hp of section 1 |
| HPhc | 2 | `G (x + 2 x[n-1] + x[n-2])` | hp | `D^2 G (1 + z^-1)^2 H_HP`, twice | hp of section 1 |

Both sections of a two-section type use the same coefficients (one coefficient set per channel), and each has its own state.

Filter states persist across notes: a trigger never clears them. Only the mute group choke clears them (`envelopes.md`, section 10). Changing the filter type switches the topology at the next frame without clearing the states.

### 4.3 Word level (exact)

Coefficient words per channel (section 5.5): `kf = F/2` and `kq = q/2` (Q15), the input gain `G` (Q15, positive), and two FIR switches `z1, z2`, each either 0 or -32768 (that is -1.0):

| Type | `z1` | `z2` |
|---|---|---|
| LP12, LP24, HPhc | -32768 | -32768 |
| bP6, BP12 | 0 | -32768 |
| HP12, HP24 | 0 | 0 |

State words per section: `lp`, `d1`, `d2`, `hp`, `bp` (all Q15). One step with input word `x`:

```
lp' = sat16(rnd( lp * 2^16 + 2 * P(kf, bp) ))
d1' = sat16(rnd( P(G, x) ))
d2' = sat16(rnd( P(G, x) - P(z1, d1) ))
hp' = sat16(rnd( P(G, x) - P(z1, d1) - P(z2, d2) - 2 * P(kq, bp) - lp' * 2^16 ))
bp' = sat16(rnd( bp * 2^16 + 2 * P(kf, hp') ))
```

`d1` and `d2` on the right are the values from the previous step, so with `z = -1` the FIR is `u = G x + d1 + d2`, which gives the `(1 + z^-1)` factors of the table. Each line is one accumulator sum: the terms are added at full precision (with 40-bit saturation) and only the stored result is rounded. `lp'` is used in `hp'`, and `hp'` in `bp'`.

Section 1 takes `x` from the VCA. Section 2 takes the section-1 word named in the table above (its new value from this frame). For the one-section types the original also runs section 2, on an unrelated memory word; its result is never heard, but its state is what a later switch to a two-section type starts from. Syd Drums feeds section 2 with 0 in that case (remaining gap, README).

The output tap word `t` (section 1 or 2, `lp`, `bp` or `hp`) enters the tail as the accumulator value `(t * 2^16) >> sh` (arithmetic shift, no rounding), where `sh` is the noise envelope exponent (`effects-and-output.md`, section 2).

## 5. Cutoff, resonance and gain (coefficient update)

### 5.1 When

The coefficients `kf`, `kq` and `G` are recomputed in the channel's Fs/32 task group (`n ≡ 16 (mod 32)`, after the gate countdown, `envelopes.md` section 6.3) and also at every envelope segment end, right after the envelope value is set to the segment goal. They are held in between, with no smoothing. Changing Filter Freq, Filter Res, Filter Env or Mix therefore takes effect at the next update. Changing Filter Type takes effect at once for the topology and the FIR switches, and at the next update for `G`.

### 5.2 Control words (set when a parameter changes)

```
base = (F == 50) ? 32767 : 655 * F                               Filter Freq F = 0..50
amt  = E == 0 ? -32767 : E == 100 ? 32767 : 655 * (E - 50)      Filter Env stored E = 0..100
g20  = (Res == 0) ? 32767 : 1638 * (20 - Res)                    Res = 0..20 (Res 0 gives 32767)
R    = qmul(g20, 29184) + 3584                                   damping, Q15
Qw   = lo + qmul(32767 - qsq(32767 - g20), hi - lo)              per-type gain, (lo, hi) in 5.4
n    = (Mix <= 20) ? 32767 : 1638 * (40 - Mix)                   Mix = 0..40
n    = qsq(n) for the one-section types LP12, bP6, HP12          (n unchanged for the others)
N    = 2 * n                                                     unsigned 16-bit word
```

`R` is `0.109375 + 0.890625 * g20/32768`: Res 0 gives `R = 32767/32768` (Q 0.5), Res 20 gives `R = 3584/32768 = 0.109` (Q 4.57). Note the rounding tie at Res = 4 (`qmul(26208, 29184)` = 23341.5, rounds to even 23342).

The two-section types apply `G`, and with it the linear `n`, in both sections, so the noise level law is `n_mix^2` for every type, the mirror of the tone law (`effects-and-output.md`).

### 5.3 Cutoff index

With `m`, `sh` the current envelope mantissa and exponent:

```
s  = sat16(rnd( base * 2^16 + (P(amt, m) >> sh) ))        one sum, rounded once
cw = qmul(s, scale) + offset                               16-bit add
cw = 0 if cw is negative
i  = cw >> 6                                               0..511
```

`scale` and `offset` per type:

| Type | LP12 | LP24 | bP6 | BP12 | HP12 | HP24 | HPhc |
|---|---|---|---|---|---|---|---|
| scale | 32767 | 32113 | 32767 | 32767 | 32113 | 31457 | 32767 |
| offset | 0 | 655 | 0 | 0 | 0 | 0 | 0 |
| fc at F = 0 / 25 / 50, e = 0 (Hz) | 50 / 1936 / 17100 | 73 / 2025 / 17100 | 50 / 1936 / 17100 | 50 / 1936 / 17100 | 50 / 1850 / 15746 | 50 / 1767 / 14498 | 50 / 1936 / 17100 |

The multiplication by `scale` always happens, also for 32767 (so `s = 32767` gives `cw = 32766`). The envelope term uses the full envelope value `m * 2^-sh`. With `E = 100` and `e = 1` the control moves across the whole range (512 index steps, 50 Hz to 17.1 kHz); `E = 0` moves it down by the same amount. Because `e` carries the velocity, the sweep depth is linear in velocity.

### 5.4 Input gain G

`(lo, hi)` for `Qw` (section 5.2), design constants of the original:

| Type | LP12 | LP24 | bP6, BP12 | HP12 | HP24 | HPhc |
|---|---|---|---|---|---|---|
| lo (Res 20) | 1812 | 2560 | 21539 | 7215 | 10240 | 2560 |
| hi (Res 0) | 5600 | 6656 | 13312 | 21048 | 26624 | 6656 |

Per update, with `cw` from 5.3 and `kq_prev` the damping word from the previous update:

```
LP12, LP24:   Gt = Qw
bP6, BP12:    Gt = sat16(rnd( 2 * P(kq_prev, Qw) ))
HP12, HP24:   c2 = qmul(cw, cw);  c3 = qmul(cw, c2)
              p  = (c3 >> 1) + (cw >> 2) + (c2 >> 2)            16-bit arithmetic shifts and adds
              Gt = qmul(32767 - qmul(p, 32000), Qw)
HPhc:         h  = sat16(rnd( R * 2^16 - P(R, R) ))             = R - R^2/32768
              Gt = qmul(32767 - qmul(cw, h), Qw)
G  = (Gt * N) >> 16                                             unsigned 16 x 16, high word
```

In real terms: `G = n * Qw` (LP), `n * Qw * 2R/D` (BP, with `D` of the previous update, so the BP peak gain per section is `2 Qw n` at any cutoff and resonance), `n * Qw * (1 - 0.9766 (c/4 + c^2/4 + c^3/2))` (HP12/HP24, compensating the growth of `D^2` with cutoff, `c = cw/32768`), `n * Qw * (1 - c (R - R^2))` (HPhc). Resulting levels per section: LP gain at DC `4 Qw n` (LP12 at Res 0: 0.68 n), BP peak `2 Qw n`, HP gain at Nyquist `D^2 G`.

### 5.5 Pole coefficients

The cutoff index `i` selects a stored coefficient `g(i)` as a mantissa and exponent: `g = gm * 2^-ge / 32768` with `gm` in 16384..32767 and `ge` an integer (-3..7). Then:

```
a   = ((P(gm, gm) >> ge) >> ge) + ((P(gm, R) >> ge) << 1)      40-bit shifts (negative = left), saturating
y   = sat16(hi16(a >> 6))                                       truncating, = (g^2 + 2Rg) / 64 in Q15
j   = y >> 6                                                    0..511 (y is never negative)
fr  = (y << 10) mod 65536                                       unsigned 16-bit fraction
w   = isq[j] + floor((isq[j+1] - isq[j]) * fr / 65536)         16-bit, = 32768 / D
kf  = sat16(rnd( P(gm, w) >> ge ))                              = g / D
kq  = sat16(rnd( P(R, w) ))                                     = R / D
```

The two tables are exact formulas:

```
fc(i)  = 50 + (17050 / 63) * (64^(i / 511) - 1)  Hz            i = 0..511 (50 Hz to 17,100 Hz)
g(i)   = tan(pi * fc(i) / Fs)
ge(i)  = the integer with 0.5 <= g(i) * 2^ge < 1
gm(i)  = round(g(i) * 2^ge(i) * 32768)
isq[j] = min(32767, round(32768 / sqrt(1 + j / 8)))             j = 0..512
```

Computed in double precision, these reproduce the original's 512 coefficient pairs and 513 inverse square roots in every entry. Above about 500 Hz, 85 index steps make one octave; one Filter Freq step is 10.2 index steps, about 0.12 octave. The index is truncated (no interpolation between steps).

## 6. Behaviours to keep

- A trigger does not reset the filter; a fast retrigger continues from the current filter state.
- Changing Filter Type changes the topology immediately without clearing states.
- Mix, Freq, Res and Filter Env changes act at the next Fs/32 update or segment end.
- Channels of the same stream group add coherently (section 2.1).
- No key tracking.

## 7. Remaining gaps

1. **Section 2 input for the one-section types**: the original runs section 2 on an unrelated memory word; Syd Drums uses 0. Only audible as the starting state of section 2 after switching from a one-section type to a two-section type while the channel sounds.
2. **Shared streams**: the XOR form for channels 2, 4, 6 rests on one reading of an instruction's operand order, confirmed only in emulation (high confidence).
