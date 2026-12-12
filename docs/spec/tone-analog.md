# Tone models: analog family (A1 to A6)

Shared behaviour (pitch, bend, punch, decay tables, Dec Lo, the sine merge, sine table, random generator, integer notation) is in [tone-common.md](tone-common.md). This file uses its notation (section 1.1 there).

## 1. Overview

| Wave | What it is |
|---|---|
| A1 | one sine from the interpolated table; no filter |
| A2 | two triangles (second one detuned by Spectra), saturated, through the timbre lowpass |
| A3 | two saws, through the timbre lowpass (32-bit states) |
| A4 | two squares, through the timbre lowpass |
| A5 | two slightly asymmetric squares, timbre lowpass, then a two-section highpass that tracks the pitch |
| A6 | one pulse with Spectra setting the width, through the timbre lowpass |

The saw, square and pulse edges and the triangle corners carry a small correction that reduces aliasing (a quadratic correction over two samples on each side of an edge, section 4). A1 to A6 update their amplitude envelope and timbre filter coefficient every 2 samples (Fs/2).

**Phase convention.** A1 reads its sine at the phase before the increment, like every sine model. The saw, triangle and pulse oscillators of A2 to A6 add the increment first and read the new phase.

## 2. Controls per wave

| Wave | Spectra | Timbre | Timb Env | Timb Dec | Unused (grey out) |
|---|---|---|---|---|---|
| A1 | - | - | - | - | Spectra, Timbre, Timb Env, Timb Dec |
| A2 to A5 | Detune: pitch of oscillator 2, off at 50 | Filter: lowpass opening | Filter env: velocity-scaled sweep depth | Filter decay | none |
| A6 | Pulse width: 50 % at 0, 25 % at 50, 0.5 % at 99 | Filter | Filter env | Filter decay | none |

Punch L1 to L3, PUP and Pdn work on all six waves.

## 3. Oscillators, detune and mix

Oscillator 0 runs at inc0 (tone-common 3.3, so it follows bend and pitch punch). For A2 to A5, oscillator 1 runs at

    inc1 = rs((inc0·Dt) >> -3)        (= round(inc0 * Dt / 4096), saturating at 32767)

recomputed every sample from the current inc0, with the detune word

    Dt(s) = min(round(4096 * R(s)), 32767)
    R(s) = 2^(s/12) / 8          for s <= 35   (semitone steps, -36 to -1 semitones)
           2^((s - 50)/180)      for 35 <= s <= 50  (fine, -100 to 0 cents)
           2^((s - 50)/168)      for 50 <= s <= 64  (fine, 0 to +100 cents)
           2^((s - 63)/12)       for s >= 64   (semitone steps, +1 to +36 semitones)

This regenerates the original table exactly. Values: s = 0: 512 (1/8), 12: 1024, 24: 2048, 35: 3866, 49: 4080, 50: 4096, 51: 4113, 64: 4340, 75: 8192, 99: 32767. Display suggestion: semitones and cents, for example "-36 st", "-6.7 ct", "+12 st".

**Mix of the two oscillators (A2 to A5).** A weight m (oscillator 0) and its complement 32767 - m. The target is 32767 at Spectra 50 and 16384 at every other value. Every 16 samples (Fs/16 group):

    m = rs(target·256 + m·32511)

That is m moving 1/128 of the way per step with a slight leak (32511 = 32767 - 256): time constant 53.4 ms (the 43 ms in an earlier note was wrong). Towards 32767 it settles at 32576, so at Spectra 50 oscillator 1 is still mixed in at 191/32767 (-44.7 dB); since its detune is then 1.0, it sits at the same pitch. Towards 16384 it settles exactly.

A1 and A6 have one oscillator.

## 4. Waveforms

All waveform words are 16-bit; ⊕ wraps.

**Edge-correction helpers (Fs/16).** For each oscillator k of A2 to A6, every 16 samples, from its current increment x (inc0, or inc1 as computed at that moment):

    sh_k = nsb(x) (redundant sign bits; 15 for x = 0)
    x' = (x << sh_k) mod 65536, or 1 if that is 0
    y_k = trunc(NUM * 32768 / x')       NUM = 16384 (A3 to A6), 8192 (A2)

When x' = 16384 with NUM = 16384 (x = 16 or 32 at the lowest pitches, or briefly during bends) the quotient 32768 does not fit; the original keeps whatever its divide unit returns, which the reference reads as -32768 (remaining gap). y_k and sh_k approximate 1/(2x) (A3 to A6) and 1/(4x) (A2) in phase units.

**Corrected saw** of phase p with offset o (o = 32768, so the saw value is p ⊕ 32768 and jumps where p crosses 0):

1. t = rs((y·p) >> -sh) (the distance to the edge in units of 2 increments, saturating);
2. w = 32767 ⊖ t; q = qmul(w, w) with w read signed (for t < 0 the wrap gives the mirror image, so q = (1 - |t|)^2 near the edge on both sides and about 0 elsewhere);
3. saw = p ⊕ o; result = saw ⊕ q if saw is negative, else saw ⊖ q.

**Triangle (A2)** of phase p, offset o = 32768 and increment x:

1. t = rs((y·p) >> -sh); w = 32767 ⊖ t; q = qmul(w, w)   (corner at p = 0)
2. u = rs((y·(p ⊕ o)) >> -sh); w' = 32767 ⊖ u; r = rs(W(q) - w'·w')   (corner at p = 32768)
3. c = qmul(r, x)
4. A = |W(p)| + (W(o) >> 1) + W(c), with p read signed: |phi| - 0.5 plus a correction scaled by the increment. The triangle word is rs(A).

**Square (A4)**: difference of two corrected saws half a period apart: sq = saw(p ⊕ 32768) - saw(p), formed in the accumulator (section 7).

**Asymmetric square (A5)**: as A4 with the second saw read at p ⊕ 33948 for oscillator 0 and p ⊕ 34367 for oscillator 1 (51.8 % and 52.4 % duty).

**Pulse (A6)**: saw(p ⊕ PW) - saw(p) with PW = 328 * (100 - Spectra), or 32767 at Spectra 0 (duty 50 % at 0, 25 % at 50, 0.5 % at 99). The width is not modulated by any envelope.

**Sine (A1)**: interpolated table read s<p> (tone-common 13).

## 5. Timbre lowpass (A2 to A6)

Four identical one-pole lowpass sections in series, each s = s·a + in·b with b = g and a = 32767 - g:

- A2, A4, A5, A6 (16-bit states): for each section A = s·a + in·b; s = rs(A); in = s. The output is the last section's A, not rounded.
- A3 (32-bit states): for each section A = mul32x16(s, a) + mul32x16(in, b), where s is the section's 32-bit state and in the previous accumulator read as (ts(in) : lo(in)); s = store32(A); in = A. The output is the last A.

**Coefficient** (every Fs/2 tick, after the timbre envelope step):

    g = rs(W(base) + e·Ev)            (saturates at 32767)
    base = min(32767, lin2(Timbre) + Track(Pitch))
    Ev = lin2(Timb Env)

- Track(p) = floor(32768 * (1 - exp(-2 * pi * f_p / Fs))), f_p = 440 * 2^((p/2 - 69)/12): the one-pole coefficient whose cutoff equals the Pitch parameter's note frequency (exact for all 256 entries). It uses the Pitch parameter only, not the played note in chromatic mode. Pitch 120: 1384, Pitch 0: 44, Pitch 255: 28874.
- e is the timbre envelope (tone-common 6, Fs/2 with the 1 ms attack). A3 sets e to the new peak at the hit; its attack branch compares with the amplitude peak and its attack flag is only cleared at power-on, so in practice A3 has an instant attack.
- Cutoff of one section: fc = -ln(1 - g/32768) * Fs / (2 * pi). Timbre 0 at Pitch 120 puts the cutoff near the fundamental (263 Hz); Timbre 49 and 50 open the filter fully (g = 32767).

## 6. Amplitude

Two 32-bit envelope values: D (body) and P (punch). The gain applied to the signal is 2P + D (A2 to A6) and the same for A1 through the sine-voice strike.

**Envelope tick (Fs/2).** Linear step of P by its decrement; then (A2 to A6) the timbre envelope step and the filter coefficient of section 5; then the body: linear step by its decrement (type L) or exponential step by its coefficient (type E).

**Decrements** (at every hit and every parameter change), with P0, D0 the values at the last hit and the Dec Lo weights of tone-common 5.5:

    Pdec = store32(mul32x16(PunchRate(Decay) >> 1, P0))
    Ddec = store32(mul32x16(LS[Decay] >> 1, qmul(w_hi, D0)) + mul32x16(LS[Dec Lo - 1] >> 1, qmul(w_lo, D0)))
    Ecoef = K<rs(w_hi·XI[Decay] + w_lo·XI[Dec Lo - 1])>

**Block exponent** (Fs/256, tone-common 5.7): checked words P and D (below 16384).

| Wave | Runs in L mode | Doubled 32-bit decrements | Doubled filter states |
|---|---|---|---|
| A1 | no | Pdec | none |
| A2, A6 | no | Pdec | the 4 LP states |
| A3 | never (no block exponent) | | |
| A4 | yes | Pdec, Ddec | the 4 LP states |
| A5 | yes | Pdec, Ddec | the 4 LP states, the stored HP input and both HP outputs |

## 7. Output per wave

m is the mix weight (section 3), G the Mix tone gain, G2 = qmul(23198, G) (1/sqrt(2) times G), n the block exponent. Per sample:

**A1.** s = s<ph0>, then ph0 = ph0 ⊕ inc0; A = (s·P) >> -1 + s·D; A = (A >> n) >> 2; out = mul32x16(A, G) >> -2.

**A2.** ph0 ⊕= inc0; T0 = triangle A of oscillator 0; inc1 as section 3; ph1 ⊕= inc1; T1 = triangle A of oscillator 1. A = rs(T1)·(32767 - m) + rs(T0)·m; x = rs(A >> -1) (the saturating "x 2"); A = (x·P) >> -1 + x·D; x = rs(A, 2); A = LP4(x) >> n; out = mul32x16(A, G2) >> -2.

**A3.** ph0 ⊕= inc0, s0 = saw(ph0); ph1 ⊕= inc1, s1 = saw(ph1). A = m·s0 + s1·(32767 - m); x = rs(A, 1); A = (x·P) >> -1 + x·D; A = A >> 2 (no rounding); A = LP4_32(A); out = mul32x16(A, G) >> -2.

**A4.** ph0 ⊕= inc0; A = -(saw(ph0)·m) + saw(ph0 ⊕ 32768)·m; ph1 ⊕= inc1; A = A - saw(ph1)·(32767 - m) + saw(ph1 ⊕ 32768)·(32767 - m); x = rs(A, 2); A = (x·P) >> -1 + x·D; x = rs(A, 1); A = LP4(x) >> n; out = mul32x16(A, G2) >> -2.

**A5.** As A4 up to the amplitude, with the second-saw offsets of section 4, then x = rs(A, 2); A = LP4(x); then the highpass:

    xo = stored input; xi = rs(A >> -2); stored input = xi
    A = xo·Cn + xi·C - y1o·Dd;  y1 = rs(A)
    A = y1o·Cn + y1·C - y2o·Dd; y2 = rs(A)
    out = mul32x16(A >> n, G) >> -1

(y1o, y2o are the previous outputs of the two sections.)

**A6.** ph0 ⊕= inc0; A = W(saw(ph0 ⊕ PW)) - W(saw(ph0)); x = rs(A, 1); A = (x·P) >> -1 + x·D; x = rs(A, 2); A = LP4(x) >> n; out = mul32x16(A, G2) >> -2.

In real terms: A2 = LP4(sat(2 * mix) * (2P + D)/4) * 0.7071 * 4 * G, A3 = LP4(mix/2 * (2P + D)/4) * 4 * G, A4 = LP4(mix/4 * (2P + D)/2) * 0.7071 * 4 * G, A5 = HP2(4 * LP4(mix/4 * (2P + D)/4)) * 2 * G, A6 = LP4(pulse/2 * (2P + D)/4) * 0.7071 * 4 * G, on the Q31 scale.

**A5 highpass coefficients** (every Fs/4 tick, from inc0):

    w4 = rs(W(inc0) >> -1)                          (2 * inc0, saturating)
    w5 = rs((w4·22446) >> -1); w5 = qmul(w5, w5)
    w  = rs(((w4·26214) >> -1) + w5·w5)              (3.2 * inc + (2.74 * inc)^4, inc as a fraction)
    C  = rs((W(16384) >> -1) + w4·(-32768))         (1 - 2 * inc0 / 32768)
    Cn = -C - 1 (one's complement of C)
    Dd = qmul(w ⊕ C, C)                              (the wrapping add makes Dd = -(2 - w - C) * C)

So each section is y[n] = C * (x[n] - x[n-1]) + |Dd| * y[n-1] with the pole near 1 - 6.4 * f/Fs: the cutoff follows the oscillator frequency, bend and pitch punch included.

## 8. Retrigger (hit)

At a hit, in this order (A2 to A6):

1. Dec Lo weights. Timbre envelope: the attack restarts towards the new peak (v if v >= e, else rs(W(e) + (W(v) >> 2))). A3 sets e itself to the peak.
2. Current values Dc = D >>> n and Pc = P >>> n (A3: no shift).
3. If v >= Dc: D = v, P = qmul(v, Pamt), old = rs(((Pc·Pamt) >> -1) + W(Dc), 2), new = rs(((v·Pamt) >> -1) + W(v), 2).
   Otherwise: D = rs(W(Dc) + (W(v) >> 2)), P = qmul(D, Pamt), old = rs(((W(P before the hit) >> -1) >> n) + W(Dc), 2), new = rs(((D·Pamt) >> -1) + W(D), 2).
   The peak values P0, D0 for the decrements become the new P and D. (In the first case the original scales the old punch part by Pamt once more; this only shifts the phase rule's threshold and is part of the behaviour.)
4. Filter states arithmetic-shifted right by n (A5 also its highpass states); with n = 16 a state becomes 0, or -1 if it was negative. n = 0.
5. Phase rule of the wave (below), then the decrements of section 6.

Phase rules, with k = 2 * divf(old, new) taken as a 16-bit word and hi(x) = floor(x / 65536) of an unsigned product:

- **A3** (both saws): if new > old: for p < 32768, p = 32768 - hi((32768 - p) * k); otherwise p = 32768 + hi((p - 32768) * k). The saw value is moved towards zero by old/new, so the output stays continuous; nothing happens when new <= old.
- **A2**: if old = 0: both phases = 16384 (rising zero crossing). Else if new > old: oscillator 0: c = 16384 (49152 if p is negative), p = c ⊕ hi(k * p) ⊖ hi(k * c). Oscillator 1, using oscillator 0's new phase: if that is non-negative, c = 16384 and p1 is first replaced by its one's complement when negative; otherwise c = 49152 and p1 is complemented when non-negative; then p1 = c ⊕ hi(k * p1) ⊖ hi(k * c). Both triangles thus restart on the same slope.
- **A6**: if old <= 1040 the phase is set to 0, otherwise it continues.
- **A4, A5**: phases run freely (no old/new values are formed).

**A1** uses the sine-voice strike of tone-common 8.1 with Wt = W(h) (w exactly 1.0), Pamt p and the cap rs((W(32767) + 2·(p·32767)) >> 2); P and D are its outputs. Its decrements are those of section 6.

## 9. Test expectations

- A1, Pitch 120, Bend 50, Punch OFF: inc0 = 450, 261.52 Hz, constant. Pitch 138: inc0 = 757, 439.93 Hz.
- A1 at MIDI velocity 127, Punch OFF: first peak 0.5 * 0.9922 = 0.496 of full scale (times G).
- A3, Pitch 120, Spectra 0: oscillator 1 increment rs(450 * 512 / 4096) = 56. Spectra 75: 900 (octave up). Spectra 99: 3600.
- A2 to A5 at Spectra 50: the mix weight settles at 32576 within a few hundred ms.
- A6, Spectra 50: pulse high for 25 % of each period.
- Timbre 50: g = 32767, the lowpass is transparent.
- Decay 25, type E, full velocity: body T60 about 0.85 s; type L: reaches zero after about 0.50 s.
- Bend raw 100, any Bend Time, full velocity: inc0 clamps at 32767 on the first pitch update.
- PUP, Pitch 120, MIDI velocity 127: inc0 = 886 for the first period (rounded to 32-sample blocks), then 450.

## 10. Remaining gaps

- The edge-correction reciprocal overflows for increments 16 and 32 (and 16 * 2^k during bends, section 4); the divide unit's result in that case is not documented. The reference assumes -32768. Only A3 to A6 at the lowest pitches are affected.
- The lowest bit of mul32x16 products (output gain, A3 filter, decrements) rests on documented instruction behaviour (tone-common G-C1).
