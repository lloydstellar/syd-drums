# Tone models: cymbals (C1, C2)

Shared behaviour is in [tone-common.md](tone-common.md). C3 is an FM wave and is specified in [tone-fm.md](tone-fm.md).

## 1. Overview

Six square-wave oscillators at fixed inharmonic ratios are summed, shaped by an amplitude envelope, and sent through a four-pole lowpass (Timbre), a two-pole resonator (Spectra) and a fixed two-pole highpass. This is the classic metallic "six squares" structure of analog cymbals and hi-hats. The squares are naive +-1 waves without any edge correction; their aliasing is part of the sound.

## 2. Controls

| Wave | Spectra | Timbre | Timb Env | Timb Dec | Unused |
|---|---|---|---|---|---|
| C1, C2 | Resonance: resonator centre, about 1.9 kHz (0) to 10 kHz (99) | Filter: lowpass opening | Filter env | Filter decay | Punch L1, L2, L3 (no effect; PUP and Pdn work) |

Upward bends are scaled down strongly (section 3).

## 3. Pitch and oscillators

**Base increment** (linear in frequency):

    b = 224 + 800 * i / 255        (130.2 Hz at i = 0, plus 1.82 Hz per step; i from tone-common 3.1)

inc0 follows tone-common 3.3, except that a positive bend depth B is first multiplied by about 1/62 (528/32768; gap G-Y1). Downward bends are not scaled.

**Partials.** Six oscillators, k = 0..5:

    inc_0 = inc0
    inc_1 = inc0 + b * c_0 / 32768
    inc_k = inc_(k-1) * (1 + c_(k-1) / 32768)     for k = 2..5

so bend and pitch punch shift partial 1 by a fixed amount (added) but scale partials 2 to 5 (multiplied). This is how the original behaves. Q15 steps c (derived: they reproduce the published ratios to all six digits):

| Wave | c_0 | c_1 | c_2 | c_3 | c_4 | ratios without bend |
|---|---|---|---|---|---|---|
| C1 | 11385 | 3847 | 6271 | 9805 | 2105 | 1, 1.34744, 1.50563, 1.79378, 2.33052, 2.48023 |
| C2 | 18521 | 3186 | 13190 | 1242 | 11683 | 1, 1.56522, 1.71740, 2.40870, 2.50000, 3.39134 |

Each oscillator outputs sq = +1 while its phase is below 32768 and -1 otherwise.

## 4. Signal chain

    x   = (A / 8) * sum over k of sq_k
    y1  = LP(x)            four identical one-pole lowpass stages
    y2  = RES(y1)          two-pole resonator
    y3  = HP(y2)           two identical one-pole highpass stages
    y   = 8 * G * y3

**Lowpass.** Each stage: y = y + b * (x - y), written exactly as y = (32767/32768 - b) * y + b * x. Coefficient, recomputed every 4 samples:

    b = min( (0.48578 * lin(Timbre) + 0.51422)^2 + e * 0.73558 * lin2(Timb Env),  32767/32768 )

Q15 constants: 15918, 16850 (these two add up to 32768), 24104. Per-stage corner -ln(1 - b) * Fs / (2 * pi): Timbre 0: 1.86 kHz, 10: 2.84 kHz, 25: 5.16 kHz, 40: 10.2 kHz, 50: open (with e = 0).

e is the timbre envelope of tone-common 6 running four times slower: per Fs/4 step e = e * (1 - ExpCoef(k) / 65536), k = round(DecayParam(Timb Dec) / 32). T60: Timb Dec 0: 13 ms, 10: 0.24 s, 25: 1.70 s, 50: 23.8 s.

**Resonator.**

    RES(z) = 0.1875 * (1 + z^-1)^2 * (1 - z^-1)^2 / (1 + (K^2 + D*K - 2) * z^-1 + (1 - D*K) * z^-2)
    K = 2 * c2(S) / 32768,   D = 2 * c3(S) / 32768,   S = Spectra raw

The numerator equals 0.1875 * (1 - z^-2)^2, so the resonator is a band-pass with double zeros at 0 Hz and at Fs/2. The denominator is that of a Chamberlin state-variable filter with frequency coefficient K and damping D. 0.1875 = 6144/32768.

c2 and c3 come from a table of Spectra pairs. Fitted cubics:

    c2(S) = 5159.6 - 5.867 S + 2.3037 S^2 - 0.006241 S^3     (maximum error 25 LSB)
    c3(S) = 9353.4 - 1.441 S - 0.1964 S^2 - 0.001415 S^3     (maximum error 7 LSB)

Response (pole frequency / peak frequency / Q / peak gain including the 0.1875):

| Spectra | 0 | 33 | 55 | 77 | 99 |
|---|---|---|---|---|---|
| pole | 1.91 kHz | 2.77 kHz | 4.32 kHz | 6.73 kHz | 10.0 kHz |
| peak | 2.20 kHz | 3.14 kHz | 4.76 kHz | 7.05 kHz | 9.95 kHz |
| Q | 1.17 | 1.34 | 1.68 | 2.20 | 3.00 |
| peak gain | 1.42 | 1.46 | 1.53 | 1.59 | 1.61 |

The exact difference equations (state order, rounding, saturation) are gap G-Y3.

**Highpass.**

    HP(z) = [ 0.66809 * (1 - z^-1) / (1 - 0.33615 * z^-1) ]^2

-3 dB at 7.98 kHz, unity gain at Nyquist. Nearest Q15 constants 21892 and 11015 (gap G-Y4).

## 5. Amplitude

A single envelope A (no punch part; L1 to L3 do nothing):

- At a hit: A = v; if v is smaller than the current A, A = A + v/4 instead (saturating at 1.0).
- Decay: E or L with Dec Lo (tone-common 5.3 to 5.5), updated every 4 samples with ExpCoef(x / 64). T60 at Decay 0 is 14 ms; the other times are as in tone-common 5.3 and 5.4.

## 6. Retrigger

The envelope follows the rule above; the timbre envelope takes e + v/4 on a softer hit. The square oscillators and the filter states are not reset.

## 7. Test expectations

- C1, pitch index 120: b = 224 + 376.47 = about 600 (348.7 Hz); partial increments about 600, 808.5, 903.4, 1076.3, 1398.3, 1488.1.
- C2, pitch index 0: increments 224, 350.6, 384.7, 539.6, 560.0, 759.7 (before rounding).
- Lowpass with Timbre 0 and e = 0: b = 0.26442, corner 1.86 kHz per stage.
- Resonator from the fitted cubics: pole at 1.92 kHz for Spectra 0 and 10.0 kHz for Spectra 99 (computed from the roots of the denominator).
- Bend raw 100 (B = 511): inc0 rises by only about 511/62 = 8.2 times the base at full velocity, so about a factor 9.2, not 512.
- Punch L3 sounds the same as Punch OFF.

## 8. Exactness gaps

- **G-Y1** Positive bend scaling: the notes give "528/32768 times 2" and also "about 1/62". 528/32768 is 1/62.06; with the extra factor 2 it would be 1/31. The bend test above assumes 1/62.
- **G-Y2** Rounding of b = 224 + 800 * i / 255 and of the partial chain.
- **G-Y3** Resonator difference equations, and the exact c2/c3 table (the cubic fits are off by up to 25 and 7 LSB).
- **G-Y4** Exact Q15 values of the lowpass, highpass and resonator constants (derived here from five-digit decimals), and the lowpass coefficient rounding.
- **G-Y5** Whether the square oscillators keep running between hits or restart (assumed free-running; the notes do not say).
- **G-Y6** Fixed-point form of x = (A/8) * sum, the "x 8" output stage and where it saturates.
