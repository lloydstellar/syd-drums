# Mix, distortion, EQ and output

This file covers the channel tail from the tone/noise sum to the stereo output, and the resampling to the host rate. Conventions are in `README.md`; `P(a, b) = 2ab` is the fractional product as an accumulator value (`noise.md`).

```
x   = (tone_c + noise_c) / 4
x   = Distortion(x)                 bypass when Distort = 0
x   = x + click_c                   click output of the previous frame
y_c = EQ_c(x)                       includes a fixed -12.00 dB at the flat setting
L   = clip(8 * sum_c gL_c * y_c[n-1])      R likewise
```

## 0. Word-level conventions for this file

The whole tail works on one 40-bit accumulator value per channel (1.0 = 2^31, saturating at the 40-bit limits after every operation). Where a 32-bit word is taken from it, it is the pair

```
W(acc) = sat16(acc >> 16) * 2^16 + (acc mod 2^16)
```

that is, the high half saturated and the low half kept raw. Above full scale this pair is "full scale plus the raw low bits", which only matters when a stage overflows.

The 32 x 16 multiply used by every stage here:

```
dmul(c, X) = floor(c * lo(X) / 2^15) + 2 * c * hi(X)
```

with `hi(X) = sat16(X >> 16)` (signed), `lo(X) = X mod 2^16` (unsigned) and `c` a 16-bit coefficient, read as unsigned for the drive, makeup and output gains and as signed for the ring sine and the EQ coefficients. The result is about `c * X / 32768`.

## 1. Mix

Mix is stored as `m = 0..40`. Display: tone `min(m, 20)`, noise `min(40 - m, 20)`, shown as for example "T 20 / N 12". 0 is noise only, 40 is tone only, 20 is both at full level.

```
tone gain  Gt = (m > 20) ? 32767 : qsq(m == 20 ? 32767 : 1638 * m)      (Mix 20 gives 32766)
noise word n  = (m <= 20) ? 32767 : 1638 * (40 - m)       (noise.md, 5.2: squared for the one-section types)
```

In real terms `Gt = (m/20)^2` up to 20 and the noise gain is `((40 - m)/20)^2` above 20. Reduction against full level: -0.9 dB at m = 19 (or 21), -6.2 dB at 14 (26), -12.0 dB at 10 (30), -24.1 dB at 5 (35), -52 dB at 1 (39), silent at 0 (40).

- The tone gain multiplies the tone model output as the model's last step (`tone-common.md`, section 9, which also gives the extra per-model factors). It is written when Mix changes and is used from the next frame on.
- The noise gain is part of the noise filter input gain `G`, updated at the next Fs/32 task or segment end (`noise.md`, section 5).
- Neither gain is smoothed.

## 2. Tail sum

```
acc = tone_acc + ((t * 2^16) >> sh)          t = noise output tap word, sh = noise envelope exponent
acc = acc >> 2                               arithmetic shift, no rounding
```

`tone_acc` is the tone model's accumulator output with the Mix tone gain applied (`tone-common.md`). Nothing is rounded here; the distortion works on the full 40-bit value.

## 3. Distortion

Common rules:

- **Distort = 0 is a hard bypass** for every type (the type's settings are not even written).
- Only the selected type's settings are rewritten when Distort or Dist Type changes; switching type re-derives them from the stored amount. No smoothing.
- The S&H phase and the ring phase are part of the channel state, start at 0 when the engine is created and are never reset by notes or preset loads. Each advances only on frames where its own type is active with Distort > 0.

### 3.1 driv (waveshaper)

Per frame, with `acc` from section 2 and the per-amount words `drive(a)`, `makeup(a)` (section 3.4):

```
v    = dmul(drive, acc)                       drive read as unsigned
i    = sat16((v << 4) >> 16)                  high half of v * 16, saturated
k    = 128 + (i >> 8)                         segment 0..255 (arithmetic shift)
fr   = (v >> 4) mod 2^16                      fraction, from the unsaturated value
y    = T[k] * 2^16 + (T[k+1] - T[k]) * fr     exact integer (16.16)
acc  = dmul(makeup, y)                        makeup read as unsigned
```

`T[0..256]` is the curve in section 3.4, at `u_k = (k - 128)/128`. Because `k` saturates but `fr` does not, inputs beyond the ends do not sit on the end point: they wander between `T[255]` and `T[256]` (or `T[0]` and `T[1]`), a ripple of at most 88 LSB on the positive rail and 49 on the negative.

Shape: `T(-1) = -1`, `T(0) = 0`, slope 1.566 at 0; on the positive side it flattens between +0.29 and +0.32 for `u` above 0.4 (maximum +0.319 at `u = 0.96`), the negative side runs on to -1. The input gain `16 * drive / 32768` goes from 0.65 (a = 1, -3.8 dB) to 15.85 (a = 50, +24.0 dB). The small-signal gain `16 * drive * 1.566 * makeup / 32768^2` is 1.01 (a = 1), 0.96 (a = 2..3), 1.54 (10), 3.11 (20), 4.44 (30), 5.19 (40), 5.56 (50). Output rails at a = 50: +0.071 and -0.224.

### 3.2 Srr (sample and hold)

```
R(a)  = qmul(qsq(a == 50 ? 0 : 32767 - 655 a), 32500) + 267      a = 1..50 (R(50) = 267)
ph'   = (ph + R) mod 65536                                        once per frame
```

On the frame where the phase passes from below 32768 to 32768 or above (a signed overflow of the 16-bit add), the input is sampled: that frame outputs `acc` unchanged and the held word becomes `sat16(acc >> 16)`. On every other frame the output is `held * 2^16` (the low half is 0). There is no bit reduction beyond this, despite the manual's "4 bit" wording. Hold rate `Fs * R / 65536`: 18.29 kHz (a = 1), 12.25 kHz (10), 4.88 kHz (25), 914 Hz (40), 155 Hz (50). `R(a) ≈ 267 + 32500 * (1 - a / 50.026)^2` is within 2.3 LSB.

### 3.3 rinG (half ring modulation)

```
s    = S(ph >> 5)                              shared sine table (tone-common.md, section 13), phase before the increment
ph'  = (ph + inc(a)) mod 65536
acc  = (acc >> 1) + dmul(s, acc)               s read as signed
```

So the output is `x * (0.5 + sin)`: half the dry signal plus the ring product, a gain that swings between -0.5 and +1.5. The carrier is `Fs * inc / 65536 = 0.58115 Hz * inc`, from 1.16 Hz (a = 1) to 2092 Hz (a = 50).

### 3.4 Distortion tables

All four are exact (they reproduce the original's integers in every used entry when evaluated in double precision as written). Where no closed formula was found, the table is given as a fitted function plus a short list of corrections; `cheb(c; t)` is the Chebyshev sum `c0*T0(t) + c1*T1(t) + ...` with `T0 = 1`, `T1 = t`, `T(n+1) = 2t*Tn - T(n-1)`.

**Ring increment**, a = 1..50:

```
inc(a) = round(8.96453 * 1.1274458^a - 8.37823)          2, 3, 4, 6, ... 3192, 3600
```

**Drive**, a = 1..50, `t = (a - 1)/24.5 - 1`:

```
drive(a) = round(cheb(cD; t)), then a = 4: one lower
cD = 19146.95857, 16693.29019, -2877.342, -1063.032314, 675.9523549, -89.55592925,
     -50.87945517, 29.25663926, -5.190640424, -1.249605838, 1.033718603, -0.2559861529
```

(1322 at a = 1, 32459 at a = 50.)

**Makeup**, `makeup(1) = 32767`; a = 2..50, `t = (a - 2)/24 - 1`:

```
makeup(a) = round(exp(cheb(cM; t))), then a = 12: one lower
cM = 9.104272681, -0.3693533518, 0.2765255212, -0.1731968567, 0.09221348489, -0.04237338077,
     0.017066243, -0.006095500431, 0.001949024805, -0.0005710990321, 0.0001421883172, -4.572888152e-05
```

(23952 at a = 2, settling at 7336 from a = 42.)

**Waveshaper curve** `T[k]`, k = 0..256, in two halves:

```
k = 0..128:    T[k] = round(cheb(cN; k/64 - 1))
               then k = 48, 120: one lower; k = 54, 85: one higher
cN = -20469.16757, 16663.43832, 4477.030735, -318.7485792, -362.1561828, 55.46384026, -35.7294652,
     -19.77686622, 5.978651644, 5.257940435, -0.5667521488, -1.274272819, 0.7092044569

k = 129..256:  T[k] = round(cheb(cP; (k - 128)/64 - 1))
               then k = 130, 151: one higher; k = 155, 176, 189, 225, 227: one lower
cP = 7829.540008, 4081.421534, -2334.613414, 1137.973537, -417.7393178, -22.32973337, 100.6769,
     -62.50561442, -56.03388549, -14.3527688, -1.875720614, -0.1178960566, 0.1384225406
```

(`T[0] = -32768`, `T[128] = 0`, maximum 10451 at k = 251, `T[256] = 10240`.) The curve is a design choice of the original with no closed form that we could find; the fit plus corrections is our compact description of it. Compute the four tables once at startup.

## 4. Click insertion

```
acc = acc + y_click * 2^16                     click output of the previous frame (click.md)
X_c = W(acc)                                   32-bit EQ input
```

The click is added after the distortion and the `/4`, so relative to tone and noise it enters at four times their scale. It is independent of Mix.

## 5. Channel EQ

A peaking EQ built as "flat gain plus band-pass":

```
H(z) = d + k * BP(z)
BP(z) = alpha (1 - z^-2) / ((1 + alpha) - 2 cos(w0) z^-1 + (1 - alpha) z^-2)
w0 = 2 pi f0 / Fs,  alpha = sin(w0) / (2 Q)          (band-pass with 0 dB peak at f0)
```

`g` is EQ Gain stored 0..48 (display `g - 24` dB), `f` is EQ Freq stored 0..50. `Q = 0.5` for `g <= 17` (-24..-7 dB) and `Q = 2.0` for `g >= 18`. In words: a cut lowers only the band; a boost lowers the whole channel by half the nominal amount and raises the band by about the other half, so "+24 dB" is +12 dB at `f0` and -12 dB everywhere else. At the flat setting the EQ is a constant -12.00 dB, which the x8 output gain compensates.

### 5.1 Structure (exact)

The EQ runs as a state-variable structure with 32-bit states `S1, S2` (accumulator values, stored as `W(.)`) and four Q15 coefficients `A, B, C, D`, per frame with input `X = X_c`:

```
S1n = S1 + 2 * dmul(A, S2)
u   = S1n + 2 * dmul(B, S2)
e   = X - u
S2n = S2 + 2 * dmul(A, e)
y   = dmul(D, X) + dmul(C, S2 + S2n)
S1  = W(S1n) ;  S2 = W(S2n) ;  Y_c = W(y)
```

All sums saturate at 40 bits; `u` and `S2 + S2n` use the unsaturated new values. `Y_c` is used by the next frame's output sum. The states are never reset; coefficient changes act at the next frame without interpolation. With `a = 2A/32768`, `b = 2B/32768`, `c = C/32768`, `d = D/32768` the structure equals `H(z)` when

```
a = 2 sin(w0 / 2) / sqrt(1 + alpha)
b = 2 alpha / ((1 + alpha) a)
k = 2c / b
```

### 5.2 Coefficients (exact)

```
A = round(16384 * a(f0, Q)),  B = round(16384 * b(f0, Q))          formulas of 5.1
f0_lo(f) = 187.358977 * 1.0867358333^f - 137.953441   Hz           used with Q = 0.5 (g <= 17)
f0_hi(f) = 187.3628 * 1.086735^f - 137.9309           Hz           used with Q = 2.0 (g >= 18)
           A of the hi set, after rounding: f = 5, 32: one lower; f = 31, 47, 50: one higher
D = (g <= 24) ? 8231 : round(32768 * 10^(-0.6 - (g - 24)/40))
C = sat16(rnd( 2 * P(K[g], B) ))
```

`f0` runs from 49.4 Hz (f = 0) via 1.36 kHz (f = 25) to 11.85 kHz (f = 50). The band weight `K[g]` (so `k = 2 K / 32768`) is piecewise polynomial in `s = (g - g0)/12`:

| `g` | `g0` | `K = round(...)` |
|---|---|---|
| 0..11 | 0 | `-3856.137363 - 1.705294706 s + 1082.085914 s^2 - 311.1608392 s^3` |
| 12..23 | 12 | `-3087.010989 + 1234.027972 s + 1852.939061 s^2` |
| 24..35 | 24 | `-0.4734970913 + 4958.957278 s + 3884.083093 s^2 - 3504.098725 s^3 + 849.7836281 s^4` |
| 36..48 | 36 | `6187.871041 + 5596.020156 s + 14458.34019 s^2 - 16707.29494 s^3 + 7043.323734 s^4 - 1278.407239 s^5` |

then `g = 19, 29, 34, 45`: one higher; `g = 25, 31`: one lower. (`K` is -3856 at g = 0, 0 at 24, 15300 at 48.) Like the waveshaper, `K` and the hi-set frequencies are design data without a closed form we could find; the polynomials plus corrections reproduce them. Resulting peak gain relative to flat: -24.0, -12.0, 0, +6.0, +12.0 dB at g = 0, 12, 24, 36, 48, with steps between that are not exactly 1 dB.

### 5.3 Display

The original's front panel labels (50 Hz, 70 Hz, ..., 12.0 kHz) differ from the real centre frequencies by up to 6 % (for example the "70 Hz" step is really 66 Hz, "1.3 kHz" is really 1.24 kHz). Syd Drums displays the real `f0_lo(f)`, with three significant digits.

## 6. Level, pan and master

```
level2 = qsq(Level == 50 ? 32767 : 655 * Level)                 Level 0..50
panL   = qsq(wl == 20 ? 32767 : 1638 * wl),  wl = (p <= 20) ? 20 : 40 - p     p = Pan 0..40
panR   = qsq(wr == 20 ? 32767 : 1638 * wr),  wr = min(p, 20)
master = qsq(M == 127 ? 32767 : 258 * M)                        M = Master Level 0..127
g      = muted ? 0 : qmul(level2, master)
TL_c   = qmul(g, panL),  TR_c = qmul(g, panR)                   the two smoother targets
```

At the centre both sides get full gain (there is no centre dip). Hard left is `panL = 1`, `panR = 0`. Level 25 is -12.05 dB, 10 is -27.97 dB, 1 is -68.0 dB. Master Level is a global plugin parameter, not part of a kit (the original's master knob is not stored in programs either); its law is the original's.

## 7. Smoothing (decision 8)

Each of the 12 gains (6 channels x L, R) passes a one-pole smoother in the Fs/4 task group of the global counter (9,521.5 Hz), pole 32640/32768, time constant 26.8 ms.

**Syd Drums (fixed):**

```
d = T - y
y = y + ceil(d / 256)     when d > 0
y = y + floor(d / 256)    when d < 0
```

Rounding the step away from zero means the smoother always reaches the target exactly.

**Original (reference mode only):** `y = floor((128 * T + 32640 * y) / 32768)`, which is `floor(y + (T - y)/256)`. A rising gain then settles at `T - 255` LSB, which makes low levels quieter than the law above and levels 1..4 silent (decision 8 calls this a bug). A falling gain reaches `T` exactly.

Start values: when the engine is created, all smoothed gains start at 0 and rise to their targets (as the original does at power-up and after a program change). When a kit preset is loaded, the gains glide from their current values to the new targets; they do not drop to 0 first. Mute and solo (channel strip) set the target to 0, so muting fades out with the same time constant.

No other parameter is smoothed: all other parameters are integer steps and take effect at the update rate of the block they belong to (see `parameters.md`, column "Read").

## 8. Output

```
acc = sum_c ( floor(gL_c * lo(Y_c) / 2^15) + 2 * gL_c * hi(Y_c) )      gL_c unsigned, Y_c of the previous frame
acc = acc << 3                                                       saturating
L   = W(acc)                                                         R likewise
```

- `Y_c` is the EQ output of the previous frame (section 5.1); `hi(Y_c)` is its saturated high half.
- **Clipping** is the saturation of the high half to 32767 or -32768; the low 16 bits keep the raw value of the unclamped sum.
- The output word is 32 bits (high word, low word). As a float: `out = word / 2^31`.
- No dither, no DC blocker, no other processing. The original's analog stage after its converter is unknown and not modelled.
- Latency inside the engine: 2 frames from the tail to the output word.
- Gain staging, EQ flat, no distortion, level 50, pan centre, master 127: `out = 0.5024 * (tone + noise) + 2.0095 * click`. Six channels at full level can sum to about +15.6 dB over a single one before the output clamps.

### 8.1 Channel outputs (multi-out)

Six optional stereo outputs, OUT 1..OUT 6, next to the main output. Each channel has an Output setting (`parameters.md`, slot 95): MAIN, or one of OUT 1..OUT 6. The sum of section 8 runs once per output bus, over the channels assigned to it:

```
acc_b = sum over channels c with output(c) = b of ( floor(gL_c * lo(Y_c) / 2^15) + 2 * gL_c * hi(Y_c) )
out_b = W(acc_b << 3)                                                  R likewise
```

- A channel plays on exactly one bus, so a channel moved to OUT n leaves the main mix. Several channels may share a bus.
- Master Level is part of `gL_c` and so applies to every bus. Each bus clips on its own.
- If the host has the selected bus disabled, the channel plays on MAIN. All channels default to MAIN, so with no routing set up the main output is the full mix, as on the original.

## 9. Resampling to the host rate

The engine always runs at Fs = 38,085.9375 Hz. Requirements for the resampler:

1. **Exact ratio.** `F_host / Fs = F_host * 2048 / 78,000,000`, for example 2048/1625 at 48 kHz, 9408/8125 at 44.1 kHz, 4096/1625 at 96 kHz. The resampler is driven by this exact rational ratio (for example a polyphase filter with an integer phase accumulator), so there is no drift over any length.
2. **Fixed latency.** The total latency is a constant whole number of host samples for a given host rate, independent of the block size, and is reported to the host. If the filter's group delay is fractional, add a fractional delay so the total becomes a whole number.
3. **Linear phase** in the passband, so the latency is the same at every frequency.
4. **Response.** Passband 0 to 17 kHz flat within +/-0.05 dB (the original's content reaches 19.04 kHz). When upsampling, stopband attenuation of at least 90 dB from 21.0 kHz (the image of 17.1 kHz content). When the host rate is below 2 x 19.04 kHz, an anti-alias low-pass below the host's Nyquist frequency.
5. **Determinism.** Output must not depend on the host block size, on real-time versus offline rendering, or on the order of host calls. Rendering the same session twice gives identical samples.
6. **Event timing.** A host event at host sample `h` maps to engine time `t = h * Fs / F_host`, with the same latency as the audio (`voice.md`, section 4). Parameter changes from the host take effect at their position in the block at engine-frame resolution; in particular, a parameter change at or before a note's position applies to that note.

## 10. Remaining gaps

None specific to this file beyond the multiply detail of `README.md` (the low bits of the mixed signed/unsigned product inside `dmul`, taken from the chip maker's documentation).
