# Mix, distortion, EQ and output

This file covers the channel tail from the tone/noise sum to the stereo output, and the resampling to the host rate. Conventions are in `README.md`.

```
x   = (tone_c + noise_c) / 4
x   = Distortion(x)                 bypass when Distort = 0
x   = x + click_c                   click output of the previous frame
y_c = EQ_c(x)                       includes a fixed -12.00 dB at the flat setting
L   = clip(8 * sum_c gL_c * y_c[n-1])      R likewise
```

## 1. Mix

Mix is stored as `m = 0..40`. Display: tone `min(m, 20)`, noise `min(40 - m, 20)`, shown as for example "T 20 / N 12". 0 is noise only, 40 is tone only, 20 is both at full level.

```
tone gain   G_t = (m / 20)^2         for m <= 20,  1 for m > 20
noise gain  G_n = 1                  for m <= 20,  ((40 - m) / 20)^2 for m > 20
```

Reduction against full level: -0.9 dB at m = 19 (or 21), -6.2 dB at 14 (26), -12.0 dB at 10 (30), -24.1 dB at 5 (35), -52 dB at 1 (39), silent at 0 (40).

- The tone gain multiplies the tone model output as the model's last step (`tone-common.md`, section 9). Proposed Q15 form, by analogy with the other 0..20 laws (gap 3): `G_t = qsq(m >= 20 ? 32767 : 1638 * m)`. A changed Mix is assumed to reach the tone model at its next Fs/32 update, like the noise gain.
- The noise gain is part of the noise filter input gain `G`, updated at the Fs/32 rate (`noise.md`, section 7). For the one-section filter types the square is applied in `G`; for the two-section types the linear value enters both sections.
- Neither gain is smoothed.

## 2. Tail sum

Tone and noise are added in the accumulator and the sum is divided by 4: `x = (tone_c + noise_c) / 4`. The tone scale entering here is model specific and defined in `tone-common.md`. The result is the distortion input.

## 3. Distortion

Common rules for the three types:

- **Distort = 0 is a hard bypass** for every type.
- The S&H phase and the ring oscillator phase run continuously and are never reset by notes.
- Parameter changes are not smoothed.

### 3.1 driv (waveshaper)

```
u    = 16 * drive(a) * x
y    = makeup(a) * T(u)
```

- `T` is a fixed asymmetric curve, defined as straight lines between 257 points at `u_k = (k - 128) / 128`, `k = 0..256`. Its shape: `T(-1) = -1`, `T(0) = 0`, slope 1.566 at 0; on the positive side it flattens out between +0.29 and +0.32 for `u` above 0.4, with its maximum +0.319 at `u = 0.96`. The negative side runs on to -1.
- `drive(a)` and `makeup(a)` are Q15 per Distort value `a = 1..50`. The input gain `16 * drive(a)` goes from 0.65 (a = 1, -3.8 dB) to 15.85 (a = 50, +24.0 dB). The small-signal gain `16 * drive * 1.566 * makeup` is 1.01 (a = 1), 0.96 (a = 2..3), 1.54 (10), 3.11 (20), 4.44 (30), 5.19 (40), 5.56 (50). Output rails at a = 50: +0.071 and -0.224.
- Fits (Q15 integers): `drive(a) ≈ 36428.5 / (1 + exp(-(a - 17.50) / 8.860)) - 3328.3` (max error 443 LSB, poor below a = 5); `makeup(a) ≈ 7275.2 + 15151.1 * exp(-0.5845 (a - 1)) + 10276.2 * exp(-0.2141 (a - 1))` (max error 65 LSB).

Word level: form `U = x * drive * 16` as a 32-bit value saturated to the range -1.0 to just under +1.0. The top 8 bits of `U` (signed) plus 128 give the segment index `k = 0..255`; the next 16 bits give the fraction `f`. Interpolate `T[k] + (T[k+1] - T[k]) * f / 65536` in 16.16 precision, then multiply by `makeup` at 32 x 16 bit precision. Because `U` saturates, inputs at or above +1 use the end of segment 255..256 and inputs at -1 use point 0.

### 3.2 Srr (sample and hold)

```
R(a) = qmul(qsq(32767 - 655 a), 32500) + 267        a = 1..50, exact (R(50) = 267)
phase <- (phase + R) mod 65536                      once per frame
```

When the phase crosses upward from 32767 to 32768 (unsigned), the current `x` is sampled and held; on all other frames the held sample is output. The held sample has the full 16-bit resolution: there is no bit reduction, despite the manual's "4 bit" wording. Hold rate `Fs * R / 65536`: 18.29 kHz (a = 1), 12.25 kHz (10), 4.88 kHz (25), 914 Hz (40), 155 Hz (50). `R(a) ≈ 267 + 32500 * (1 - a / 50.026)^2` is within 2.3 LSB of the integer form.

### 3.3 rinG (half ring modulation)

```
y     = x * (0.5 + S(phase))          S = 2048-point sine, index = phase >> 5 (phase truncated to 11 bits)
phase <- (phase + inc(a)) mod 65536    the sine uses the phase before the increment
f_carrier = Fs * inc(a) / 65536 = 0.58115 Hz * inc(a)
```

`S` is assumed to be the shared sine table of `tone-common.md` section 13. The 0.5 dry term makes this half ring modulation, half tremolo. `inc(a)` runs from 2 (a = 1, 1.16 Hz) to 3600 (a = 50, 2092 Hz), roughly exponential above a = 10 (about +13.7 % per step). Fit: `inc(a) ≈ 7.6816 * exp(0.12455 a) - 6.846` (max error 7.6 %, worst at the low end).

## 4. Click insertion

The click output of the previous frame (`click.md`) is added after the distortion and before the EQ. It is added after the `/4`, so relative to tone and noise it enters at four times their scale. It is independent of Mix.

## 5. Channel EQ

A peaking EQ built as "flat gain plus band-pass":

```
H(z) = d + k * BP(z)
BP(z) = alpha (1 - z^-2) / ((1 + alpha) - 2 cos(w0) z^-1 + (1 - alpha) z^-2)
w0 = 2 pi f0 / Fs,  alpha = sin(w0) / (2 Q)          (band-pass with 0 dB peak at f0)
```

| Quantity | Rule |
|---|---|
| `f0` | `187.84 * 1.086644^f - 138.49` Hz for EQ Freq `f = 0..50` (fit, max error 0.18 %); 49 Hz at 0, 1.36 kHz at 25, 11.8 kHz at 50 |
| `Q` | 0.5 for EQ Gain stored 0..17 (-24..-7 dB), 2.0 for 18..48 (-6..+24 dB) |
| `d` | `8231 / 32768` (-12.00 dB) for `g <= 24`; `0.2512 * 10^(-(g - 24) / 40)` for `g > 24` |
| `k` | cut, `g < 24`: about `0.2512 * (10^((g - 24) / 20) - 1)`; boost, `g > 24`: about `0.2512 * (10^((g - 24) / 40) - 10^(-(g - 24) / 40))`; 0 at `g = 24` |

`g` is EQ Gain stored 0..48 (display `g - 24` dB). In words: a cut lowers only the band; a boost lowers the whole channel by half the nominal amount and raises the band by about the other half, so "+24 dB" is +12 dB at `f0` and -12 dB everywhere else. At the flat setting the EQ is a constant -12.00 dB, which the x8 output gain compensates.

### 5.1 Structure

The original runs the EQ as a state-variable structure with four coefficients, Q15 words `A, B, C, D`:

```
a = 2A / 32768,  b = 2B / 32768,  c = C / 32768,  d = D / 32768
s1     = s1 + a * s2
e      = x - s1 - b * s2
s2_new = s2 + a * e
y      = d * x + c * (s2 + s2_new)
s2     = s2_new
```

This equals `H(z)` above when

```
a = 2 sin(w0 / 2) / sqrt(1 + alpha)
b = 2 alpha / ((1 + alpha) a)
c = k * b / 2
```

(derived from the transfer function of the structure; checked numerically). States are 32-bit; the products are 32 x 16 bit. The coefficient rounding is gap 2.

### 5.2 Display

The original's front panel labels (50 Hz, 70 Hz, ..., 12.0 kHz) differ from the real centre frequencies by up to 6 % (for example the "70 Hz" step is really 66 Hz, "1.3 kHz" is really 1.24 kHz). Syd Drums displays the real `f0` from the formula, with three significant digits.

## 6. Level, pan and master

```
gL_c = level2 * master * panL,  gR_c = level2 * master * panR        Q15, rounded products
level2 = (Level / 50)^2                         Level 0..50
panL   = min(1, ((40 - p) / 20)^2)              p = Pan stored 0..40, 0 = hard left, 20 = centre
panR   = min(1, (p / 20)^2)
master = (M / 127)^2                            M = Master Level 0..127
```

At the centre both sides get full gain (there is no centre dip). Hard left is `panL = 1`, `panR = 0`.

Proposed integer forms (assumed by analogy with the click level and Mix; gap 3):

```
level2 = qsq(Level == 50 ? 32767 : 655 * Level)
panL   = qsq((40 - p) >= 20 ? 32767 : 1638 * (40 - p))
panR   = qsq(p >= 20 ? 32767 : 1638 * p)
master = round(32767 * (M / 127)^2)             our own (not in the original's programs); M = 127 gives 32767
gL_c   = qmul(qmul(level2, master), panL)       likewise gR_c
```

Master Level is a global plugin parameter, not part of a kit (the original's master knob is not stored in programs either).

## 7. Smoothing (decision 8)

Each of the 12 gains (6 channels x L, R) passes a one-pole smoother in the Fs/4 task group (9,521.5 Hz), time constant 26.9 ms, in Q15 integers. The target `T` is the gain from section 6 (0 while the channel is muted).

**Syd Drums (fixed):**

```
d = T - y
y = y + ceil(d / 256)     when d > 0
y = y + floor(d / 256)    when d < 0
```

Rounding the step away from zero means the smoother always reaches the target exactly.

**Original (reference mode only):** `y = y + floor((T - y) / 256)`. A rising gain then settles at `T - 255` LSB, which makes low levels quieter than the law above and levels 1..4 silent (decision 8 calls this a bug).

Start values: when the engine is created, all smoothed gains start at 0 and rise to their targets (as the original does at power-up and after a program change). When a kit preset is loaded, the gains glide from their current values to the new targets; they do not drop to 0 first. Mute and solo (channel strip) set the target to 0, so muting fades out with the same time constant.

No other parameter is smoothed: all other parameters are integer steps and take effect at the update rate of the block they belong to (see `parameters.md`, column "Read").

## 8. Output

```
L = clip(8 * sum_c gL_c * y_c[n-1])        R likewise
```

- Each term is a fractional Q15 x Q15 product; the six terms are summed in the 40-bit accumulator and multiplied by 8 (shift left by 3 bits).
- `y_c[n-1]`: the EQ output of the previous frame.
- **Clipping** is a hard clamp at +/-1.0. Only the high 16 bits clamp (to 32767 or -32768); the low 16 bits keep the raw value of the unclamped sum.
- The output word is 32 bits (high word, low word). As a float: `out = word / 2^31`.
- No dither, no DC blocker, no other processing. The original's analog stage after its converter is unknown and not modelled.
- Latency inside the engine: 2 frames from the tail to the output word.

### 8.1 Channel outputs (multi-out)

Optional six stereo outputs, one per channel: `L_c = clip(8 * gL_c * y_c[n-1])`, `R_c` likewise, with the same arithmetic and clamp as the main output. The main output always carries the full mix.

## 9. Resampling to the host rate

The engine always runs at Fs = 38,085.9375 Hz. Requirements for the resampler:

1. **Exact ratio.** `F_host / Fs = F_host * 2048 / 78,000,000`, for example 2048/1625 at 48 kHz, 9408/8125 at 44.1 kHz, 4096/1625 at 96 kHz. The resampler is driven by this exact rational ratio (for example a polyphase filter with an integer phase accumulator), so there is no drift over any length.
2. **Fixed latency.** The total latency is a constant whole number of host samples for a given host rate, independent of the block size, and is reported to the host. If the filter's group delay is fractional, add a fractional delay so the total becomes a whole number.
3. **Linear phase** in the passband, so the latency is the same at every frequency.
4. **Response.** Passband 0 to 17 kHz flat within +/-0.05 dB (the original's content reaches 19.04 kHz). When upsampling, stopband attenuation of at least 90 dB from 21.0 kHz (the image of 17.1 kHz content). When the host rate is below 2 x 19.04 kHz, an anti-alias low-pass below the host's Nyquist frequency.
5. **Determinism.** Output must not depend on the host block size, on real-time versus offline rendering, or on the order of host calls. Rendering the same session twice gives identical samples.
6. **Event timing.** A host event at host sample `h` maps to engine time `t = h * Fs / F_host`, with the same latency as the audio (`voice.md`, section 4). Parameter changes from the host take effect at their position in the block at engine-frame resolution; in particular, a parameter change at or before a note's position applies to that note.

## Exactness gaps

1. **Distortion tables.** The 257-point waveshaper curve has no formula yet (only its shape is described); `drive(a)` and `makeup(a)` are fits with 443 and 65 LSB maximum error; the ring rate `inc(a)` is a fit with 7.6 % error; the 2048-point sine table's amplitude and rounding are not specified. The rounding inside the waveshaper interpolation and the ring product `x * (0.5 + S)` is not specified at word level.
2. **EQ coefficients.** `f0` is a fit (0.18 %), and the source mentions separate centre frequencies for the two Q settings that are not given here. `k` is described only approximately ("about"). The rounding of `A, B, C, D` to Q15 and of `d` for boosts is not known.
3. **Gain laws.** The integer forms of the Mix, Level and Pan laws and the order of the products in `gL_c` (section 6) are assumed.
4. **Tail alignment.** The exact accumulator scaling of `(tone + noise) / 4` and of the click insertion (which bits are kept, where rounding happens before the distortion and the EQ) needs confirming.
5. **Bypassed oscillators.** Whether the Srr phase and the ring phase advance while Distort = 0 or while another type is selected is not known; it only changes the starting phase after switching.
6. **S&H sampling frame.** Section 3.2 assumes the new sample is output on the frame where the phase crosses; it might appear one frame later.
