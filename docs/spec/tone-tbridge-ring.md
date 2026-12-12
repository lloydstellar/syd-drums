# Tone models: T-bridge and ring (t1, r1, r2)

Shared behaviour and the integer notation are in [tone-common.md](tone-common.md); the timbre lowpass used by r1/r2 is the 16-bit four-section lowpass of [tone-analog.md](tone-analog.md) section 5.

## 1. Overview

| Wave | What it is |
|---|---|
| t1 | two sines that each start well above their pitch and drop to it within about one period, like an analog T-bridge drum circuit; Timbre crossfades between them |
| r1 | ten sine partials at inharmonic ratios, ring-modulated by a sine and mixed with half the dry sum, through the timbre lowpass |
| r2 | the same with a different, steeper partial set |

## 2. Controls per wave

| Wave | Spectra | Timbre | Timb Env | Timb Dec | Unused |
|---|---|---|---|---|---|
| t1 | Osc 2 pitch: 0.473x at 0, 2x at 50, 8.23x at 99 | Osc mix: from oscillator 1 to oscillator 2 | Mix velocity: harder hits move the mix towards oscillator 2 | Osc 2 decay: decay time of oscillator 2 relative to oscillator 1 | none |
| r1, r2 | Mod pitch: modulator 0.473x at 0, 2x at 50, 8.23x at 99 | Filter | Filter env | Filter decay | none |

All punch modes work on all three waves.

## 3. The Spectra pitch curves

- **t1 oscillator 1** is inc_1 of the shared increment chain (tone-common 3.3) with S1 = Shift(s) = round(1024 * (2^((s - 50)/24) - 1)) and a_1 = 32767: in real terms (inc0 + b) * (1 + Shift/1024), the octave transposed in quarter-tone steps over -3 to +2 octaves. Shift is exact (s = 0: -782, 25: -527, 50: 0, 75: 1084, 99: 3192). A bend moves oscillator 1 by fewer octaves than oscillator 0, because b enters unbent.
- **r1/r2 modulator**: increment im = rs((Rm·inc0) >> -4) with Rm = round(4096 * 2^((s - 50)/24)) (exact): im = inc0 * Rm / 2048, so twice the bent fundamental at Spectra 50.

## 4. t1

**Oscillators.** Two sines read interpolated. Oscillator k runs at

    i_k = rs(4 * inc_k * m_k + W(inc_k))        (inc_k * m_k read as an unsigned product)

that is inc_k * (1 + m_k / 16384), with the sweep word m_k updated every sample before use of the next sample: m_k = ts(m_k·c_k) (truncating). Order per sample: new m words are formed from the old ones, the old ones set i_0, i_1, then s_k = s<ph_k> and ph_k = ph_k ⊕ i_k.

**Pitch drop.** At every hit m_0 = m_1 = 32767, so oscillator k starts at about three times its pitch and falls back within its first period. Every 16 samples (Fs/16 group) each oscillator gets

    P_k = floor(65535 / inc_k)            (period in samples, unsigned division)
    c_k = F(P_k >> 1)

where F is the exponential helper below: c_k = 32768 * exp(-4.1447 / (P_k / 2)), so m falls by e^-8.29 (about 1/4000) per period.

The factor 3 depends on one of the multiply details of README gap 1: the reference reads the unsigned multiply into the accumulator as shifted left by one, as it does for every 32x16 product. If the instruction did not shift, the start would be twice the pitch (an octave). This is the one place in the tone models where that detail is audible; see "Remaining gaps".

**Exponential helper F(x)** (also used by the noise envelope's LFO and clap modes, envelopes.md):

- x <= 4: F(x) = round(32768 * 10^(-1.8 / x)), F(0) = 1 (values 1, 519, 4125, 8231, 11627);
- x >= 5: q = trunc(-135812 / x) (towards zero); p2 = qmul(q, q); p3 = qmul(q, p2); p5 = qmul(p2, p3); p4 = qmul(p2, p2); p6 = qmul(q, p5); p7 = qmul(q, p6);

      F(x) = rs(2^31 + W(q) + p2·16384 + p3·5461 + p4·1365 + p5·273 + q·p6 + q·p7)

  A power series of exp(q/32768): the first five terms are the Taylor terms 1/2, 1/6, 1/24, 1/120; the last two terms are added with weight 1 instead of 1/720 and 1/5040, as the original does. F(5) = 12784 against 14304 for the true exponential; from x = 16 up it is within 1 LSB. Verified for every x against the original routine (`spec_tone_expF.py`).

**Crossfade.** At each hit: k = qmul(rs(W(lin(Timbre)) + lin(Timb Env)·v), 50), 0..50 (the sum saturates at 32767). Then w0 = X0[k], w1 = X1[k] with

    X0[k] = 32767                                       for k <= 25
    X0[k] = round(32768 * 10^(-0.36 * (k - 25) / 20))   for k > 25     (down to -9 dB at 50)
    X1[0] = 0
    X1[k] = round(32768 * 10^((-6 - 0.96 * (25 - k)) / 20))   for 1 <= k <= 25   (-29 dB to -6 dB)
    X1[k] = min(32767, round(32768 * 10^(-6 * (50 - k) / 25 / 20)))   for k > 25   (-6 dB to 0 dB)

Both tables are exact. Timbre moves the mix from oscillator 0 alone (k = 0) to oscillator 1 at full level with oscillator 0 at -9 dB (k = 50); Timb Env adds velocity times amount to k. (An earlier note gave k = 0..100; the product is formed with 50, not 100.)

**Hit.** In this order: crossfade; m_0 = m_1 = 32767; hold counters H_k = P_k (the periods of the last Fs/16 update); Dec Lo weights; oscillator 0 by the sine-voice strike of tone-common 8.1 with w = w0, Pamt p and the cap rs((32767·w0 + 2·(p·32767)) >> 2), giving P and D0; oscillator 1: N = rs(w1·h), O = D1 >>> n, (ph_1, D1) = merge_half(N, ph_1, O, 32767); n = 0; then the decrements.

**Envelopes** (Fs/2 tick): linear step of P; then for oscillator 0 and then oscillator 1: if H_k > 0, H_k = H_k - 1 and nothing else; otherwise a linear step (type L) or exponential step (type E) of D_k. The hold therefore lasts two periods of the oscillator.

**Decrements.** P: store32(mul32x16(PunchRate(Decay) >> 1, P0)). D0: as tone-analog section 6 (rates LS[Decay] >> 1 and LS[Dec Lo - 1] not halved, E index rs(w_hi·XI[Decay] + w_lo·XI[Dec Lo - 1])). D1 uses Decay scaled by Timb Dec through the factor q(td) of tone-partials.md section 5, applied four times:

- rt = fT^4, rr = fR^4 (four pf_mul steps from 1.0);
- t1 = max(pf_apply(rt, XI[Decay]), 8), tl1 = max(pf_apply(rt, XI[Dec Lo - 1]), 8);
- r1 = min(512 * (pf_apply(rr, x) mod 65536), 9021634) with x = ((LS[Decay] >> 1) >> 9) mod 65536 read signed; rl1 the same from LS[Dec Lo - 1] (not halved);
- decrement store32(mul32x16(r1, qmul(w_hi, D1_0)) + mul32x16(rl1, qmul(w_lo, D1_0))), coefficient K<rs(w_hi·t1 + w_lo·tl1)>.

In real terms oscillator 2's decay time is q^4 times oscillator 1's: 0.0039 (the floor) for Timb Dec 0 to 11, 0.477 at 25, 1.0 at 50.

**Output.** A = (s_0·P) >> -1 + s_0·D0 + s_1·D1; A = ((A >> n) >> 3); out = mul32x16(A, G) >> -2. In real terms ((2P + D0) sin(ph_0) + D1 sin(ph_1)) / 2 * G.

**Block exponent** (Fs/256): in both E and L mode; checked words P, D0, D1; doubled decrements of P, D0 and D1; no filter states.

## 5. r1, r2

**Partials.** Ten sines read truncated, at inc_0..inc_9 of the shared chain (tone-common 3.3) with S1 = T2 = 0 and these step words (design data of the two waves, given as numbers):

| k | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| r1 a_k | 15729 | 17934 | 14738 | 17568 | 15420 | 17258 | 15740 | 16916 | 15683 |
| r2 a_k | 32767 | 32767 | 32767 | 20480 | 15124 | 12072 | 10082 | 9156 | 7910 |

Resulting ratios: r1 1, 1.48, 2.291, 3.32, 5.10, 7.50, 11.45, 16.95, 25.70, 38.00; r2 1, 2, 4, 8, 13, 19, 26, 34, 43.5, 54. Each increment clamps at 32767, so high partials stop rising at high pitch and alias.

**Signal**, per sample (phases read before they advance; the modulator likewise):

1. A = sum over k = 0..9 of (for k = 0, 1 first two times s_k·P) + s_k·A_k.
2. sm = s[phm >> 5]; phm = phm ⊕ im (section 3).
3. x = rs(A, 4); A = x·16384 + sm·x; x = rs(A >> -1).
4. A = LP4(x) >> n; out = mul32x16(A, G) >> -1.

In real terms y = LP4(2 * (sum/16) * (0.5 + sin(phm))) * 2 * G: ring modulation plus half the dry sum. The 0.5 is a constant of the original that nothing changes.

**Envelope tick (Fs/4).** Linear step of P; timbre envelope (attack 3441 per tick to the peak, then exponential decay with Ct = K[rs(XI[Timb Dec]·1024)], tone-common 6); coefficient g = rs(W(base) + e·Ev) with base and Ev as in tone-analog section 5; then the ten partial bodies: each a linear step by its own decrement (type L) or an exponential step by one shared coefficient (type E).

**Decrements.** P: store32(mul32x16(PunchRate(Decay), P0)). Partial k: store32(mul32x16(LS[Decay], qmul(w_hi, g_k)) + mul32x16(LS[Dec Lo - 1], qmul(w_lo, g_k))). Shared coefficient K<rs(w_hi·XI[Decay] + w_lo·XI[Dec Lo - 1], 1)>. The Fs/4 tick and the unhalved rates cancel: amplitude decay times equal tone-common 5 (Decay 25: punch 42 ms, L 0.50 s, E T60 0.85 s). Only the timbre envelope runs slower (tone-common 6).

**Random weights** (at each hit, 9 draws for k = 1..9): w_0 = 32767; J as tone-common 11, J_1 = J >> 1, J_k = J for k >= 2; q_k = qmul(J_k, r); w_k = rs((((q_k >> 1) + 16384)·32767) >> -1). Because of the saturation, the variation only lowers a partial (by up to 50 % for partial 1 and up to 100 % for the others).

**Hit.** In this order: random weights; Dec Lo weights; timbre envelope peak (v if v >= e, else rs(W(e) + (W(v) >> 2))) with the attack restarted; partial 0 by the sine-voice strike of tone-common 8.1 with w = w_0, Pamt p and the cap rs((32767·w_0 + 2·(p·32767)) >> 2), giving P and A_0; partials k = 1..9: N = rs(w_k·h), O = A_k >>> n, (ph_k, A_k) = merge_full(N, ph_k, O, 32767); the lowpass states arithmetic-shifted right by n (n = 16 leaves 0, or -1 for a negative state); n = 0; decrements.

**Block exponent** (Fs/256): in both modes; checked words: the ten partial amplitudes (P is not checked but is doubled, so a large P can wrap); doubled decrements: P and the ten partials; doubled states: P and the four lowpass states.

## 6. Test expectations

- t1, Pitch 120, Spectra 50: oscillator 1 settles at increment 900 (2x); Spectra 0 at 213, Spectra 99 at 3705.
- t1 hit: oscillator 0 starts near 1350 (three times 450) and is within 0.03 % of 450 one period later.
- t1, Timbre 0, Timb Env 0: k = 0, only oscillator 0 sounds.
- r2, Pitch 120: partial increments 450, 900, 1800, 3600, 5850, 8550, 11700, 15300, 19575, 24300; from Pitch raw 131 (inc0 = 619) partial 9 clamps at 32767.
- r1/r2, Spectra 50: modulator at twice the fundamental.
- r1, Decay 25, L1: the punch part lasts about 42 ms.
- r1/r2 with the generator forced to r = 0: all partials at w = 32767.

## 7. Remaining gaps

- **t1 sweep start (3x or 2x).** The start pitch of the t1 sweep depends on whether the unsigned multiply into the accumulator is shifted left in fractional mode (README gap 1). The reference assumes it is (start at 3x); the hardware is not available to check. All other effects of that detail are in the lowest bit.
- The lowest bit of mul32x16 and divf results (tone-common G-C1).
- The Timb Dec factor used for oscillator 2's decay is a fit (tone-common G-C2).
