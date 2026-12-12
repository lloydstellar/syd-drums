# Noise source and noise filter

Conventions (Q15, `rnd`, `qmul`, frame grid) are in `README.md`. The noise envelope that drives the VCA and the cutoff modulation is in `envelopes.md`.

## 1. Signal flow

```
noise generator (one per instrument, one step per frame)
  -> channel noise word w_c        channels 1/3/5 and 2/4/6 share a stream (default)
  -> VCA: rnd(e_c * w_c)           e_c = noise envelope, velocity is inside e_c
  -> 1 or 2 identical filter sections, chosen by Filter Type
     input gain G includes the Mix noise gain
  -> noise_c, added to the tone in the tail: (tone + noise) / 4
noise envelope e_c also moves the filter cutoff (Filter Env)
```

There is no key tracking: the cutoff never follows pitch or note number.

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

The word for a frame is formed from the state before that frame's step (`README.md`, render order step 1). The same channel word also feeds the click generator's noise bursts (`click.md`).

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

`v_in = rnd(e_c * w_c)`: the noise word multiplied by the current noise envelope value, rounded to Q15 before the filter. The envelope value changes at F2 (every second frame, `envelopes.md`) and is held in between. Velocity is already inside `e_c` (the envelope peak equals the velocity), so noise level and filter sweep depth are linear in velocity.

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

The section is realised as a Chamberlin state-variable filter fed through a short FIR with zeros at Nyquist. With frequency coefficient `F = 2g/D` and damping `q = 2R/D`, one step for input `u` is:

```
lp <- lp + F * bp          (uses bp from the previous step)
hp <- u - lp - q * bp      (uses the new lp and the previous bp)
bp <- bp + F * hp
```

This has the same poles as the bilinear section above (its denominator is `A(z) / D^2`). From `u` the three outputs are `lp = F^2 z^-1 U / (A/D^2)`, `bp = F (1 - z^-1) U / (A/D^2)` and `hp = (1 - z^-1)^2 U / (A/D^2)`. The FIR in front, the input gain `G` and the output tap per type are:

| Type | Sections | FIR in front of each section, `u =` | Output tap | One section's response | Section 2 input |
|---|---|---|---|---|---|
| LP12 | 1 | `G (x + 2 x[n-1] + x[n-2])` | lp | `4 G z^-1 H_LP` | |
| LP24 | 2 | same | lp | `4 G z^-1 H_LP`, twice | lp of section 1 |
| bP6 | 1 | `G (x + x[n-1])` | bp | `2 D G H_BP` | |
| BP12 | 2 | same | bp | `2 D G H_BP`, twice | bp of section 1 |
| HP12 | 1 | `G x` | hp | `D^2 G H_HP` | |
| HP24 | 2 | same | hp | `D^2 G H_HP`, twice | hp of section 1 |
| HPhc | 2 | `G (x + 2 x[n-1] + x[n-2])` | hp | `D^2 G (1 + z^-1)^2 H_HP`, twice | hp of section 1 |

Both sections of a two-section type use the same `g`, `R` and `G`, and each has its own FIR and its own state.

Filter states persist across notes: a trigger never clears them. Only the mute group choke clears them (`voice.md`). Changing the filter type switches the topology at once, at the next frame, without clearing the states.

### 4.3 Word level

All filter states (`lp`, `bp`, `hp` and the FIR delay taps) are 16-bit words, rounded (convergent) and saturated every time they are stored. Intermediate sums and products use the 40-bit accumulator. A floating-point version of section 4.1 gives the right frequency response but not the original's quantisation noise or its saturation at high resonance and gain. The exact order in which `G` and the FIR taps are applied, and where the rounding happens inside one step, is gap 6 below.

## 5. Cutoff

### 5.1 Control word

All values Q15:

```
base = (Filter Freq F == 50) ? 32767 : 655 * F              F = 0..50
amt  = Filter Env E: E = 0 -> -32767, E = 100 -> +32767,
       otherwise (E - 50) * 655                              E = stored 0..100 (display -50..+50)
s    = clip(base + qmul(amt, e), -32768, 32767)              e = current noise envelope value (Q15, includes velocity)
W0   = max(0, round(s * scale / 32768) + offset)             scale, offset per type (5.2)
i    = floor(W0 / 64)                                        cutoff index 0..511
```

The sum `base + amt * e` is clipped before the type scaling and `W0` cannot go below 0, so the effective control range is 0..1. With `E = +50` and `e = 1` the control moves across the whole range (512 index steps, 50 Hz to 17.1 kHz); `E = -50` moves it down by the same amount. Because `e` carries the velocity, the sweep depth is linear in velocity.

### 5.2 Type scaling

| Type | LP12 | LP24 | bP6 | BP12 | HP12 | HP24 | HPhc |
|---|---|---|---|---|---|---|---|
| scale / 32768 | 1.0 | 0.98 | 1.0 | 1.0 | 0.98 | 0.96 | 1.0 |
| offset | 0 | 655 | 0 | 0 | 0 | 0 | 0 |
| fc at F = 0 / 25 / 50, e = 0 (Hz) | 50 / 1936 / 17100 | 73 / 2025 / 17100 | 50 / 1936 / 17100 | 50 / 1936 / 17100 | 50 / 1850 / 15746 | 50 / 1767 / 14498 | 50 / 1936 / 17100 |

"1.0" means a pass-through of `s` (no multiplication).

### 5.3 Index to frequency

```
fc(i) = 270.633 * 1.0081719^i - 220.633  Hz         i = 0..511
g(i)  = tan(pi * fc(i) / Fs)
```

`fc(0) = 50 Hz`, `fc(511) = 17.1 kHz`. Above about 500 Hz, 85 index steps make one octave; one Filter Freq step is 10.2 index steps, about 0.12 octave. The formula is a fit to the original's 512-entry table with a maximum error of 0.18 Hz (0.003 %). The index is truncated (no interpolation between steps).

### 5.4 Update rate

The cutoff, the coefficients `F` and `q` and the input gain `G` are recomputed in the Fs/32 task group (1,190 Hz) and also at every envelope segment end (`envelopes.md`), and held in between. There is no smoothing. Changing Filter Freq, Filter Res, Filter Env or Mix therefore takes effect at the next update.

## 6. Resonance

```
qn   = 1638 * (20 - Res)                       Q15, Res = 0..20   (Res 0 -> 32760)
R    = (qmul(qn, 29184) + 3584) / 32768        29184 / 32768 = 0.890625
```

So `R = 0.109375 + 0.890625 * q` with `q = qn / 32768` (close to `(20 - Res)/20`). Res 0 gives `R = 32761/32768`, about 1.0 (Q 0.5); Res 20 gives `R = 0.109` (Q 4.57). Note the rounding tie at Res = 4 (`1638 * 16 * 29184 / 32768 = 23341.5`), which rounds to even (23342).

## 7. Input gain G

```
q      = qn / 32768                                  from section 6
Qw     = lo + (hi - lo) * (1 - (1 - q)^2)           per type, (lo, hi) / 32768:
           LP12 (1812, 5600)   LP24 (2560, 6656)   bP6 and BP12 (21539, 13312)
           HP12 (7215, 21048)  HP24 (10240, 26624) HPhc (2560, 6656)
n_mix  = 1 for Mix <= 20,  (40 - Mix) / 20 for Mix > 20        (Mix stored 0..40, 0 = noise only)
n      = n_mix^2 for the one-section types (LP12, bP6, HP12)
         n_mix   for the two-section types (applied in both sections, so n_mix^2 in total)
c      = W0 / 32768                                  the cutoff control word of 5.1
G = n * Qw                                           LP12, LP24
G = n * Qw * 2R / D                                  bP6, BP12   (D from the previous update)
G = n * Qw * (1 - 0.9766 * (c/4 + c^2/4 + c^3/2))   HP12, HP24
G = n * Qw * (1 - c * (R - R^2))                     HPhc
```

Resulting levels per section: LP gain at DC = `4 Qw n` (LP12 at Res 0: 0.68 n); BP peak gain = `2 Qw n`, independent of cutoff and resonance; HP gain at Nyquist = `D^2 G` (the polynomial compensates the growth of `D^2` with cutoff). For every type the overall Mix law on the noise is `n_mix^2`, the mirror of the tone law (`effects-and-output.md`).

## 8. Behaviours to keep

- A trigger does not reset the filter; a fast retrigger continues from the current filter state.
- Changing Filter Type changes the topology immediately without clearing states.
- Mix, Freq, Res and Filter Env changes act at the next Fs/32 update.
- Channels of the same stream group add coherently (section 2.1).
- No key tracking.

## Exactness gaps

1. **Cutoff table.** `fc(i)` is a fit (max error 0.18 Hz). The original stores `g` per index; its word format (it exceeds 1.0, reaching about 6.3 at the top) is not specified here, nor is the computation of `D`, `F = 2g/D` and `q = 2R/D` (square root, divide, rounding). Needed: an exact rule for the stored coefficient per index and for the derived coefficients.
2. **Type scale factors** 0.98 and 0.96 are given to two decimals; the exact Q15 multipliers are not known.
3. **Gain `Qw`, the HP compensation polynomial and the HPhc term**: formulas are exact in shape, but the integer evaluation order and rounding are not specified.
4. **Order of operations inside one section step**: where `G` multiplies, how the FIR taps are summed and scaled to avoid overflow, and which intermediate values are rounded to 16 bits.
5. **Cutoff control sum**: section 5.1 assumes the product `amt * e` is rounded to Q15 before it is added to `base`; it may instead be summed at full precision and rounded once after the clip.
6. **Task phase**: the coefficient update is assumed to run in the Fs/32 group (`n ≡ 16 (mod 32)`); the "segment end" updates happen in the envelope step.
7. **Shared streams**: the XOR form for channels 2, 4, 6 rests on one reading of an instruction's operand order. High confidence, not confirmed on hardware; the reference emulator settles it.
