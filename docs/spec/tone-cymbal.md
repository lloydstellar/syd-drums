# Tone models: cymbals (C1, C2)

Shared behaviour is in [tone-common.md](tone-common.md). C3 is an FM wave and is specified in [tone-fm.md](tone-fm.md).

## 1. Overview

Six square-wave oscillators at fixed inharmonic ratios are summed, shaped by an amplitude envelope, and sent through a four-pole lowpass (Timbre), a two-pole resonator (Spectra) and a fixed two-pole highpass. This is the classic metallic "six squares" structure of analog cymbals and hi-hats. The squares are naive +-1 waves without any edge correction; their aliasing is part of the sound.

## 2. Controls

| Wave | Spectra | Timbre | Timb Env | Timb Dec | Unused |
|---|---|---|---|---|---|
| C1, C2 | Resonance: resonator centre, about 1.9 kHz (0) to 10 kHz (99) | Filter: lowpass opening | Filter env | Filter decay | Punch L1, L2, L3 (no effect; PUP and Pdn work) |

Upward bends are scaled down strongly (tone-common 3.4: B * 528/32768).

## 3. Pitch and oscillators

**Base increment** (linear in frequency, exact): b = round(224 + 800 * i / 255), 130.2 Hz at i = 0 plus 1.82 Hz per step (i from tone-common 3.1).

inc0 follows tone-common 3.3. A positive bend depth is first multiplied by 528/32768 = 1/62.06 through a pseudo-float multiply (tone-common 3.4); the research note's "times 2" is the factor of the fractional product, which that multiply removes. Downward bends are not scaled.

**Partials.** Six oscillators at inc_0..inc_5 of the shared chain (tone-common 3.3) with S1 = T2 = 0 and these step words (design data of the two waves, given as numbers):

| Wave | a_1 | a_2 | a_3 | a_4 | a_5 | ratios without bend |
|---|---|---|---|---|---|---|
| C1 | 11385 | 3847 | 6271 | 9805 | 2105 | 1, 1.34744, 1.50563, 1.79378, 2.33052, 2.48023 |
| C2 | 18521 | 3186 | 13190 | 1242 | 11683 | 1, 1.56522, 1.71740, 2.40870, 2.50000, 3.39134 |

Bend and pitch punch shift partial 1 by a fixed amount (added) and scale partials 2 to 5. The phases are not cleared when the wave is selected; after power-on they start at 7, 1229, 2351, 3433, 4567, 5669.

## 4. Signal chain

In real terms:

    x   = (A / 8) * sum over k of sq_k          sq_k = +1 while phase_k < 32768, else -1
    y1  = LP(x)            four identical one-pole lowpass stages
    y2  = RES(y1)          two-pole resonator, band-pass
    y3  = HP(y2)           two identical one-pole highpass stages
    y   = 8 * G * y3

**Per sample (integer form).** The phases advance first and the squares read the new phases (naive squares, no edge correction):

1. ph_k = ph_k ⊕ inc_k for k = 0..5.
2. B = sum over k of (A·4096 - (A·8192 if ph_k >= 32768)); x = rs(B).
3. Lowpass, four stages: y_j = rs(y_j·a + x·b); x = y_j. Call the result y4.
4. Resonator, with the old states p, q, r, v:

       p' = rs(W(p) + 2·(c2·v))
       B0 = y4·6144;  q' = rs(B0)
       r' = rs(B0 + W(q))
       t' = rs(B0 + W(q) + W(r) - 2·(c3·v) - W(p'))
       v' = rs(W(v) + 2·(c2·t'))

   (2·(a·b) means the fractional product taken twice.) This is a state-variable filter with frequency word 2 * c2 and damping 2 * c3, fed through (1 + z^-1)^2 * 0.1875 (6144/32768); t is its high-pass output, so RES(z) = 0.1875 * (1 - z^-2)^2 / (1 + (K^2 + D*K - 2) z^-1 + (1 - D*K) z^-2) with K = 2 c2 / 32768, D = 2 c3 / 32768.
5. Highpass, with tp the previous t: z' = rs(tp·(-21892) - z·(-11015) + t'·21892); tp = t'; B = -(w·(-11015)) + z'·21892 + z·(-21892); w' = rs(B). Each stage is 0.66809 (1 - z^-1) / (1 - 0.33615 z^-1): -3 dB at 7.98 kHz, unity gain at Nyquist.
6. out = mul32x16(B >> n, G) >> -3.

**Resonator pair** (c2, c3) per Spectra value S, fitted polynomials in x = S / 99:

    c2(S) = round(5134.946 + 11.8 x + 19315.906 x^2 + 791.464 x^3 - 6050.954 x^4 + 1888.2 x^5)
    c3(S) = round(9347.446 - 23.276 x - 2430.844 x^2 - 698.693 x^3 - 163.486 x^4 - 124.815 x^5)

Both are within 1 LSB of the original table; with these one-step corrections to the rounded values they are exact (decision 8, "correction lists"):

| | Spectra values with +1 | with -1 |
|---|---|---|
| c2 | 55, 57, 88, 90 | 77, 98 |
| c3 | 7, 8, 14, 40, 46, 47, 89, 90, 92 | 23, 25, 68, 69, 77, 78 | Response (pole frequency / peak frequency / Q / peak gain including the 0.1875):

| Spectra | 0 | 33 | 55 | 77 | 99 |
|---|---|---|---|---|---|
| pole | 1.91 kHz | 2.77 kHz | 4.32 kHz | 6.73 kHz | 10.0 kHz |
| peak | 2.20 kHz | 3.14 kHz | 4.76 kHz | 7.05 kHz | 9.95 kHz |
| Q | 1.17 | 1.34 | 1.68 | 2.20 | 3.00 |
| peak gain | 1.42 | 1.46 | 1.53 | 1.59 | 1.61 |

**Lowpass coefficient** (every Fs/4 tick, after the timbre envelope step): b = rs(W(base) + e·TE) (saturating at 32767), a = 32767 ⊖ b, with

    base = qmul(u, u),  u = qmul(15918, lin(Timbre)) ⊕ 16850 (read signed; Timbre 50 gives u = -32768 and base = 32767)
    TE   = qmul(lin2(Timb Env), 24103)

In real terms b = (0.48578 * lin(Timbre) + 0.51422)^2 + e * 0.73558 * lin2(Timb Env). Per-stage corner -ln(1 - b) * Fs / (2 * pi): Timbre 0: 1.86 kHz, 10: 2.84 kHz, 25: 5.16 kHz, 40: 10.2 kHz, 50: open (with e = 0).

e is the timbre envelope of tone-common 6 at Fs/4 with Ct = K[rs(XI[Timb Dec]·1024)] and no attack. T60: Timb Dec 0: 13 ms, 10: 0.24 s, 25: 1.70 s, 50: 23.8 s.

## 5. Amplitude

A single envelope A (no punch part; L1 to L3 do nothing), updated every 4 samples after the lowpass coefficient: linear step by rate (type L, clamped at 0) or exponential step by kexp (type E). Recomputed at every hit and parameter change from the start value Ai:

    rate = store32(mul32x16(LS[Decay], qmul(w_hi, Ai)) + mul32x16(LS[Dec Lo - 1], qmul(w_lo, Ai)))
    kexp = K<rs(w_hi·XI[Decay] + w_lo·XI[Dec Lo - 1], 1)>

T60 at Decay 0 is 14 ms; the other times are as in tone-common 5.3 and 5.4.

**Block exponent** (Fs/256, in both E and L mode): if n < 16 and A < 16384: A, the four lowpass states, tp, z, w, p, q, r and v are doubled (16-bit), rate is doubled as a plain 32-bit shift (no saturation), n = n + 1. (t is recomputed every sample and is not doubled.)

## 6. Retrigger (hit)

In this order: Dec Lo weights; timbre envelope e = v if v >= e, else rs(W(e) + (W(v) >> 2)); Ac = A >>> n; A = v if v >= Ac, else rs(W(Ac) + (W(v) >> 2)); Ai = A; every filter state (lowpass, tp, z, w, p, q, r, v) arithmetic-shifted right by n (with n = 16 a state becomes 0, or -1 if it was negative, and Ac = 0); n = 0; recompute. The amplitude is v itself, not v/8 as in the FM models; the "x 8" of the output stage restores the level. The square phases are not touched.

## 7. Test expectations

- C1, pitch index 120: b = 600 (348.7 Hz); partial increments 600, 808, 903, 1076, 1398, 1488 (chain of tone-common 3.3).
- C2, pitch index 0: increments 224, 351, 385, 540, 560, 760.
- Lowpass with Timbre 0 and e = 0: b = qmul(16850, 16850) = 8665 (0.26442), corner 1.86 kHz per stage.
- Bend raw 100 on C1: start ratio 1 + 511/62.06 = 9.23.

## 8. Remaining gaps

- The lowest bit of mul32x16 results (tone-common G-C1).
