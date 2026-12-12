# Tone models: partial bank (H1 to H7, P1 to P4, d1 to d11)

Shared behaviour is in [tone-common.md](tone-common.md). This file covers 23 waves that share one model: a bank of sine partials, each with its own frequency, strike amplitude and decay. The waves differ only in their data (section 9). d10 and d11 are the two extra waves (decision 10, section 8).

## 1. Overview

A channel playing one of these waves runs N sine partials: N = 2 for H1, 14 for P4, 16 for all others. Partial 0 is the fundamental. It has two amplitude parts: a body part that decays like the other partials and a punch part that falls linearly and fast. Every other partial has one amplitude.

| Waves | What they are |
|---|---|
| H1 | fundamental plus one partial an octave up (moved by Spectra), both interpolated sines; no random variation |
| H2 | harmonics 1 to 16, amplitudes about 1/k (saw-like) |
| H3 | fundamental plus even harmonics 2, 4 ... 30 |
| H4 | 1, 2 (silent, strike 0), then odd harmonics 3, 5 ... 29: square-like plus the fundamental |
| H5 | half-integer series 1, 1.5, 2 ... 8.5 |
| H6 | geometric series with ratio about 2^(1/3) (stacked major thirds), slightly irregular |
| H7 | geometric series with ratio about 4/3 (stacked fourths) |
| P1 to P4 | bars and plates (marimba, vibraphone and similar): strong modes near integer ratios (P1: 3.97 and 9.80 at -9 to -11 dB; P2: 3.92 at -5 dB; P3: 4.01 at -7 dB) and sparse high modes up to 45 to 160 times the fundamental |
| d1 to d9, d10, d11 | drum heads: inharmonic membrane-like mode sets, first overtone at 1.30 to 1.73, clusters of close modes (d1: 2.01, 2.16, 2.23), amplitudes falling 15 to 55 dB over 16 modes |

Update rates: increments every 32 samples, amplitude decay every 4 samples (H1: every 2), block exponent every 256 samples, oscillators every sample.

## 2. Controls

| Waves | Spectra | Timbre | Timb Env | Timb Dec | Unused |
|---|---|---|---|---|---|
| H1 | Partial pitch: upper partial 0.47x (0), 2x (50), 8.2x (99) | Partials: number of partials struck at full level | Brightness: velocity-dependent level of the partials above that number | Upper decay: how much faster each further partial dies | none |
| H2 to H7 | Stretch: compresses (below 50) or stretches (above 50) the series | Partials | Brightness | Upper decay | none |
| P1 to P4, d1 to d11 | Overtone tune: moves all overtones against the fixed fundamental (head against body), -50 to +49 quarter tones | Partials | Brightness | Upper decay | none |

All punch modes work. In short: Timbre picks how many partials keep their full strike level and the long body decay, Timb Env makes the partials above them brighter with velocity, and Timb Dec sets how much shorter each further partial rings.

## 3. Frequencies

Inputs: base increment b (tone-common 3.2), bend and pitch punch (tone-common 3.4 to 3.6), Spectra s, and the wave's frequency steps a_k (Q15 words, section 9).

**Spectra terms.** Each wave has one of two Spectra modes:

- Overtone shift (H1, P, d waves): S1 = Shift(s) = round(1024 * (2^((s - 50)/24) - 1)) (exact; -782 at 0, 0 at 50, 3192 at 99; the same function as tone-tbridge-ring.md section 3), T2 = 0. The overtones move by -50 to +49 quarter tones against the fixed fundamental.
- Stretch (H2 to H7): S1 = 0 and the stretch word

      T2 = x + qmul(x, x), x = floor((s - 50) * 655 / 8)      for s >= 50
      T2 = floor(-431 * (50 - s) / 4)                          for s < 50

  (exact; T2 runs from -5388, -0.164, at Spectra 0 to +4502, +0.137, at Spectra 99).

**Increments** are the shared chain of tone-common 3.3 with these S1 and T2 and a_1..a_15, recomputed every 32 samples. In real terms, without bend and punch:

    r_1 = (1 + a_1)(1 + S1/1024)(1 + t2)
    r_k = (1 + a_1)(1 + S1/1024) * product over j = 2..k of (1 + t2 + a_j) * (1 + t2)

with a_k = a_k/32768 and t2 = T2/32768. The overtone-shift waves keep the fundamental and transpose the whole overtone set; the stretch waves bend the harmonic series. A bend or pitch punch moves partial 1 by an added amount, so it slightly changes the interval between the fundamental and the overtones. High partials clamp at 32767 at high pitch (P2 partials 11 to 15 already do at Pitch 120) and then all sit at Fs/2.

**Oscillators.** 16-bit phases. Partial 0 and both H1 partials read the sine table interpolated; all other partials read it truncated (tone-common 13).

## 4. Strike amplitudes

Inputs: velocity v, Timbre t, Timb Env te, the wave's strike amplitudes b_k (Q15, section 9), the block exponent n at the hit.

1. **Open count.** Tb = min(32767, round(655.36 * t)) (exact); K = qmul(N - 1, Tb). For N = 16: Timbre 0: 0, 5: 2, 10: 3, 15: 4, 20: 6, 25: 8, 30: 9, 35: 11, 40: 12, 45: 13, 50: 15. Ties round to even: Timbre 5 gives 1.5 to 2, Timbre 25 gives 7.5 to 8 (P4: 6.5 to 6, H1: 0.5 to 0, so H1 counts 1 only from Timbre 26 up).
2. **Random depth.** J = 32767 - (32767 >> n) (tone-common 11); H1: J = 0. J_1 = J >> 1, J_k = J for k >= 2. For each k = 1..N - 1, in order, one generator value r is drawn and q_k = qmul(J_k, r); the variation factor is F_k = (q_k >> 1) + 16384 (0.5 to 1.5 times 16384).
3. **Partials up to K:** S_0 = b_0; S_k = rs((F_k·b_k) >> -1) for k = 1..K.
4. **Partials above K (brightness):** tv = qmul(v, lin(te)).
   - tv > 8191: x = rs(((tv - 8192)·10923) >> -2); idx = qmul(x, 127) (0..127); rho = Roll[idx]. With run = 1.0 = (-1, 16384) and, for each k = K+1..N-1 in order, run = pf_mul(rho, run): S_k = rs((F_k·pf_apply(run, b_k)) >> -1).
   - tv <= 8191: rho = Roll[0], X = (0, qmul(4 tv, 4 tv)); for each k: run = pf_mul(rho, run); S_k = rs((F_k·pf_apply(pf_mul(run, X), b_k)) >> -1).
   - S_k = 0 for k >= N.

   Roll is a 128-entry pseudo-float table of the per-partial rolloff: Roll[i] = (0, floor(32768 * 10^(dB/20))) for i < 64 with dB = (i - 64) * 6/64; Roll[64] = (0, 32767); Roll[i] = (-1, floor(16384 * 10^(dB/20))) for i > 64 with dB = (i - 64) * 1.5/64. Exact. So rho runs from -6 dB per partial (0.501) to +1.48 dB per partial (1.185).

In real terms: soft hits or low Timb Env roll the partials above K off by up to 6 dB each (plus (4 tv)^2 below a quarter of full brightness), hard hits with high Timb Env lift them by up to 1.5 dB each, and a hit into a decaying channel varies each level randomly.

**Starting amplitudes.** Partial 0 follows the sine-voice strike of tone-common 8.1 with w = S_0 = b_0, p = Pamt and the cap rs((32767·b_0 + 2·(p·32767)) >> 2): its punch part P and body part D become g_0 and g_1. Partials k >= 1 merge N_k = rs(S_k·h), h = v >> 1, with their old amplitude (section 7); from silence A_k = N_k. These start values g are also the reference for the linear decay.

## 5. Decay

Inputs: Decay d, Dec Lo dl (on or OFF), Decay type, open count K, Timb Dec td.

**Timb Dec factor.** q(td) = 2^Lq(td), a per-partial time factor (1/64 at Timb Dec 0, 0.47 at 15, 0.83 at 25, 1.0 at 50), with Lq a piecewise polynomial in x:

| td | x | Lq coefficients c0..cn (Lq = sum c_i x^i) |
|---|---|---|
| 0..11 | td / 12 | -5.999993, 4.06763, 0.373193, -0.117519, 0.093623, -0.334173, 0.064745 |
| 12..29 | (td - 12) / 18 | -1.852472, 5.328175, -3.784412, -5.294851, 0.368211, 29.869897, -49.388106, 32.597068, -8.047081 |
| 30..50 | (td - 30) / 20 | -0.203455, 0.199036, -0.016791, 0.03437, -0.013189 |

It is stored as two pseudo-floats: fR = 1/q with eR chosen so that 16384 <= mR = round(2^eR * 32768 / q) <= 32767, and fT = q with eT = -2 - eR and mT = min(32767, round(q * 2^eT * 32768)). The fit alone leaves mT off by 1 in 21 of 51 entries and mR by up to 2 in 25; these one-step corrections to the rounded mantissas make both tables exact (decision 8, "correction lists"):

| | Timb Dec values with +1 | with -1 | with -2 |
|---|---|---|---|
| mT | 5, 10, 18, 22, 23, 27, 28, 31, 32, 40, 42 | 11, 15, 20, 25, 29, 30, 35, 37, 38, 47 | |
| mR | 1, 2, 12, 19, 20, 25, 29, 30, 36 | 4, 5, 9, 13, 16, 17, 22, 23, 28, 31, 40, 41, 42, 44, 45 | 32 |

The exponents eR and eT need no correction.

**Per-partial time words.** Entry 0 is the body of partial 0, entry k partial k. T0 = XI[d], R0 = LS[d]; with Dec Lo on, TL = XI[dl - 1], RL = LS[dl - 1] (envelopes.md section 2). Recomputed with the decrements (tone-common.md 10):

- entry 0: tidx = T0, tlo = TL, rdec = R0, rlo = RL;
- partials 1..K: tidx = max(T0, 205), tlo = max(TL, 205), rdec = min(R0, 9021634), rlo = min(RL, 9021634);
- partials k > K, in order: rt = pf_mul(fT, rt), rr = pf_mul(fR, rr) (both start at 1.0 = (-1, 16384), so rt = q^(k-K)); tidx = max(pf_apply(rt, T0), 205), tlo = max(pf_apply(rt, TL), 205); rdec = min(512 * (pf_apply(rr, x) mod 65536), 9021634) with x = (R0 >> 9) mod 65536 read as a signed word, and rlo the same from RL.
- For a 14-partial wave (P4) the time entries 14 and 15, and the frequency steps a_14 and a_15 of tone-common 3.3, are not rewritten; they keep the values of an earlier wave (power-on values in the original: time words 50, rates 2^31 - 1, frequency steps 0). Syd Drums creates its engine with the INIT program applied, as a program load does, so a fresh channel holds the INIT wave's (d1) words there; the comparison with the reference loads INIT into the reference first. Their amplitudes stay at 1 LSB after a merge (section 7), so this is about -90 dB, but it is needed for a bit-exact match.

The x mask in the linear rate is a quirk of the original: for Decay 0 to 2 the upper partials' linear rates come out smaller than intended. It is part of the sound.

**Decrements** (at every hit and after every recompute), with the Dec Lo weights w_hi, w_lo of the last hit (tone-common 5.5):

- punch part: d0 = store32(mul32x16(PunchRate(d), g_0));
- amplitude j = 1..16 (body, then partials 1..15), using time entry j - 1: lin_j = store32(mul32x16(rdec, qmul(w_hi, g_j)) + mul32x16(rlo, qmul(w_lo, g_j))) and expc_j = K<rs(w_hi·tidx + w_lo·tlo, 1)>.

**Update** every 4 samples: linear step of the punch part by d0; then for j = 1..16 a linear step by lin_j (type L) or an exponential step by expc_j (type E).

Real-terms reading: the body and partials 1..K ring with the Decay time (but never shorter than the floor 205, about 85 ms T60, for the partials), each partial above K rings q times shorter than the one below, and the linear decay of every partial ends at a time set only by its rate. Body times at full velocity are those of tone-common 5.3 and 5.4.

**H1** differs: it updates every 2 samples; entry 0 uses rdec = R0 >> 1 but rlo = RL (not halved, so its Dec Lo share of an L decay runs twice as fast); partial 1 is always treated as "above K" with the factors applied four times (rt = fT^4, rr = fR^4, the rate formula starting from R0 >> 1), whatever Timbre is; its punch decrement uses PunchRate(d) >> 1; and its exponential index is rs(w_hi·tidx + w_lo·tlo) without the halving.

**Block exponent** (every 256 samples): if n < 16 and all 17 amplitude words (punch part, body, 15 partials; H1: 3) are below 16384, double d0 and all 16 linear decrements (40-bit shift, upper word saturating), double the 17 upper words (16-bit), leave the lower words alone, and n = n + 1. This runs in both E and L modes.

## 6. Output

Per sample, before the phases advance:

1. A = (s<ph_0>·P) >> -1 + s<ph_0>·D + sum over k = 1..15 of s[ph_k >> 5]·A_k (H1: s<ph_1>·A_1, interpolated).
2. A = (A >> n) >> (w1 + 4) (H1: >> n, then >> 3).
3. out = mul32x16((ts(A) : lo(A)), G) >> -4 (H1: >> -3).

w1 per wave (section 9): 0 for H1, P3 and d1 to d4, d7 to d11; 1 for d5, d6, P1, P2, P4; 2 for H2 to H7. In real terms out = G * 2^-w1 * ((2P + D) sin(phase_0) + sum A_k sin(phase_k)) on the Q31 scale (the 4 lowest bits are lost before the final shift). The original computes an extra -3 dB factor for H1 and then discards it; H1 has none.

## 7. Retrigger

Nothing is reset. At a hit, in this order: strike amplitudes (section 4, including the N - 1 draws), Dec Lo weights, then:

- Partial 0: the sine-voice strike of tone-common 8.1 (half merge, cap from section 4).
- Partials k = 1..15 (all 15 for every 16-word wave, also P4, whose S_14 = S_15 = 0): N_k = rs(S_k·h), O = A_k >>> n, (ph_k, A_k) = merge(N_k, ph_k, O, cap 32767), half variant for k = 1, full variant for k >= 2 (tone-common 8.2). g_(k+1) = A_k. The lower words are not touched. H1 merges only partial 1 (half).
- n = 0, then the decrements of section 5 with the new g and weights.

## 8. The extra waves d10 and d11

The original has two complete partial-bank waves (codes 19 and 20) that its panel skips. Syd Drums offers them after the 38 originals (decision 10).

- **Code 19** has its own inharmonic mode set: first overtone at 1.495, dense pairs at 2.286/2.320 and 2.534/2.573, top mode at 5.22. All 16 modes lie within 5.22 times the fundamental, the most compact set of all drum heads (d1 to d9 reach 6.2 to 14.8).
- **Code 20** has exactly the frequency steps of d9, with a darker strike: partials 3 to 15 are 1 dB (partials 3, 4) to 7 dB (partial 12) quieter than in d9.

Both use the overtone-shift Spectra mode and attenuation 0, like the d waves.

**Proposed names: d10 (code 19) and d11 (code 20).** They are drum-head waves in every respect (same model, same Spectra mode, same output level as d1 to d9, and code 20 is a variant of d9), so the d prefix tells users what to expect and puts them next to the other heads in their mind. Names like X1/X2 would suggest a separate engine, which they are not. The original never displays these codes, so there is no clash. Program files keep storing the codes 19 and 20.

## 9. Per-wave data

For each wave: a_k are the frequency steps (Q15, section 3), b_k the strike amplitudes (Q15, section 4), the ratio at Spectra 50 follows from the a_k, and "ref. inc" is the increment the reference produces at Pitch 120, Spectra 50, no bend, no punch (a test vector; the chain of tone-common 3.3 reproduces all 336). The a_k, b_k, N, Spectra mode and w1 of each wave are design data of the original, given here as numbers because they are per-wave sound settings, not something a formula generates.

#### H1

N = 2, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 |
|---|---|---|
| a_k | - | 32767 |
| b_k | 32767 | 32767 |
| ratio (S 50) | 1 | 2 |
| ref. inc | 450 | 900 |

#### H2

N = 16, Spectra mode: stretch (kind 2), attenuation w1 = 2

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 32767 | 16384 | 10923 | 8192 | 6554 | 5461 | 4681 | 4096 | 3641 | 3277 | 2979 | 2731 | 2521 | 2341 | 2185 |
| b_k | 32767 | 16423 | 11627 | 8231 | 6538 | 5193 | 4629 | 4125 | 3677 | 3277 | 2920 | 2603 | 2320 | 2068 | 1642 | 1464 |
| ratio (S 50) | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 7.9999 | 8.9999 | 9.9999 | 11 | 12 | 13.0001 | 14.0003 | 15.0005 | 16.0008 |
| ref. inc | 450 | 900 | 1350 | 1800 | 2250 | 2700 | 3150 | 3600 | 4050 | 4500 | 4950 | 5400 | 5850 | 6300 | 6750 | 7200 |

#### H3

N = 16, Spectra mode: stretch (kind 2), attenuation w1 = 2

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 32767 | 32767 | 16384 | 10923 | 8192 | 6554 | 5461 | 4681 | 4096 | 3641 | 3277 | 2979 | 2731 | 2521 | 2341 |
| b_k | 32767 | 16423 | 11627 | 8231 | 6538 | 5193 | 4629 | 4125 | 3677 | 3277 | 2920 | 2603 | 2320 | 2068 | 1642 | 1464 |
| ratio (S 50) | 1 | 2 | 3.9999 | 5.9998 | 7.9998 | 9.9998 | 11.9999 | 13.9997 | 15.9996 | 17.9995 | 19.9996 | 21.9996 | 23.9997 | 25.9999 | 28.0002 | 30.0006 |
| ref. inc | 450 | 900 | 1800 | 2700 | 3600 | 4500 | 5400 | 6300 | 7200 | 8100 | 9000 | 9900 | 10800 | 11700 | 12600 | 13500 |

#### H4

N = 16, Spectra mode: stretch (kind 2), attenuation w1 = 2

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 32767 | 16384 | 21845 | 13107 | 9362 | 7282 | 5958 | 5041 | 4369 | 3855 | 3449 | 3121 | 2849 | 2621 | 2427 |
| b_k | 32767 | 0 | 16423 | 11627 | 8231 | 6538 | 5193 | 4629 | 4125 | 3677 | 3277 | 2920 | 2603 | 2320 | 2068 | 1642 |
| ratio (S 50) | 1 | 2 | 3 | 4.9999 | 6.9998 | 8.9997 | 10.9997 | 12.9997 | 14.9996 | 16.9995 | 18.9994 | 20.9992 | 22.9992 | 24.9989 | 26.9985 | 28.9982 |
| ref. inc | 450 | 900 | 1350 | 2250 | 3150 | 4050 | 4950 | 5850 | 6750 | 7650 | 8550 | 9450 | 10350 | 11250 | 12150 | 13050 |

#### H5

N = 16, Spectra mode: stretch (kind 2), attenuation w1 = 2

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 16384 | 10923 | 8192 | 6554 | 5461 | 4681 | 4096 | 3641 | 3277 | 2979 | 2731 | 2521 | 2341 | 2185 | 2048 |
| b_k | 32767 | 16423 | 11627 | 8231 | 6538 | 5193 | 4629 | 4125 | 3677 | 3277 | 2920 | 2603 | 2320 | 2068 | 1642 | 1464 |
| ratio (S 50) | 1 | 1.5 | 2 | 2.5 | 3 | 3.5 | 4 | 4.5 | 5 | 5.5001 | 6.0001 | 6.5002 | 7.0003 | 7.5004 | 8.0005 | 8.5005 |
| ref. inc | 450 | 675 | 900 | 1125 | 1350 | 1575 | 1800 | 2025 | 2250 | 2475 | 2700 | 2925 | 3150 | 3375 | 3600 | 3825 |

#### H6

N = 16, Spectra mode: stretch (kind 2), attenuation w1 = 2

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 8908 | 8505 | 8341 | 8548 | 8537 | 8565 | 8528 | 8521 | 8503 | 8567 | 8513 | 8496 | 8522 | 8517 | 8512 |
| b_k | 32767 | 16423 | 11627 | 8231 | 6538 | 5193 | 4629 | 4125 | 3677 | 3277 | 2920 | 2603 | 2320 | 2068 | 1642 | 1464 |
| ratio (S 50) | 1 | 1.2718 | 1.602 | 2.0097 | 2.534 | 3.1942 | 4.0291 | 5.0777 | 6.3981 | 8.0583 | 10.1651 | 12.806 | 16.1263 | 20.3203 | 25.6019 | 32.2524 |
| ref. inc | 450 | 572 | 721 | 904 | 1140 | 1437 | 1813 | 2285 | 2879 | 3626 | 4574 | 5762 | 7256 | 9143 | 11520 | 14512 |

#### H7

N = 16, Spectra mode: stretch (kind 2), attenuation w1 = 2

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 11028 | 10844 | 10982 | 11011 | 10923 | 10947 | 10941 | 11048 | 10954 | 10977 | 10964 | 10967 | 10979 | 10972 | 10971 |
| b_k | 32767 | 16423 | 11627 | 8231 | 6538 | 5193 | 4629 | 4125 | 3677 | 3277 | 2920 | 2603 | 2320 | 2068 | 1642 | 1464 |
| ratio (S 50) | 1 | 1.3365 | 1.7789 | 2.375 | 3.1731 | 4.2308 | 5.6443 | 7.5288 | 10.0672 | 13.4326 | 17.9324 | 23.9325 | 31.9424 | 42.6448 | 56.924 | 75.9826 |
| ref. inc | 450 | 601 | 800 | 1068 | 1427 | 1903 | 2539 | 3387 | 4528 | 6042 | 8066 | 10765 | 14368 | 19182 | 25605 | 32767 |

#### P1

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 1

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 31775 | 16636 | 11034 | 8380 | 19820 | 7385 | 3343 | 20497 | 15833 | 1830 | 469 | 10697 | 483 | 6347 | 598 |
| b_k | 32767 | 328 | 1036 | 9235 | 1163 | 1642 | 11627 | 1163 | 583 | 292 | 164 | 116 | 92 | 52 | 29 | 29 |
| ratio (S 50) | 1 | 1.9697 | 2.9697 | 3.9697 | 4.9849 | 8 | 9.803 | 10.8031 | 17.5606 | 26.0457 | 27.5003 | 27.8939 | 36.9997 | 37.5451 | 44.8174 | 45.6353 |
| ref. inc | 450 | 886 | 1336 | 1786 | 2243 | 3599 | 4411 | 4861 | 7901 | 11719 | 12373 | 12550 | 16647 | 16893 | 20165 | 20533 |

#### P2

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 1

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 31457 | 32767 | 8922 | 13107 | 16805 | 26053 | 13497 | 12465 | 10755 | 9316 | 8166 | 7263 | 6380 | 6165 | 5309 |
| b_k | 32767 | 1036 | 18427 | 0 | 0 | 9235 | 734 | 3277 | 1843 | 463 | 130 | 232 | 146 | 33 | 15 | 15 |
| ratio (S 50) | 1 | 1.96 | 3.9199 | 4.9872 | 6.9821 | 10.5628 | 18.9611 | 26.7711 | 36.9549 | 49.084 | 63.0387 | 78.7484 | 96.2029 | 114.9338 | 136.5576 | 158.6823 |
| ref. inc | 450 | 882 | 1764 | 2244 | 3142 | 4753 | 8532 | 12047 | 16629 | 22087 | 28366 | 32767 | 32767 | 32767 | 32767 | 32767 |

#### P3

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 32569 | 16683 | 10923 | 12721 | 25191 | 12861 | 10387 | 6315 | 1857 | 6973 | 2434 | 2142 | 3613 | 6624 | 751 |
| b_k | 32767 | 463 | 368 | 14637 | 184 | 232 | 823 | 207 | 146 | 52 | 52 | 92 | 26 | 26 | 21 | 15 |
| ratio (S 50) | 1 | 1.9939 | 3.0091 | 4.0121 | 5.5697 | 9.8515 | 13.7181 | 18.0666 | 21.5483 | 22.7695 | 27.6149 | 29.6661 | 31.6053 | 35.0901 | 42.1835 | 43.1503 |
| ref. inc | 450 | 897 | 1354 | 1805 | 2506 | 4433 | 6172 | 8129 | 9695 | 10245 | 12425 | 13348 | 14221 | 15789 | 18980 | 19415 |

#### P4

N = 14, Spectra mode: overtone shift (kind 1), attenuation w1 = 1

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 29491 | 14314 | 31568 | 21336 | 32767 | 10822 | 19971 | 15164 | 6026 | 5435 | 5081 | 9634 | 4051 |
| b_k | 32767 | 0 | 16423 | 10362 | 6538 | 4629 | 3277 | 2068 | 1464 | 1036 | 734 | 519 | 413 | 328 |
| ratio (S 50) | 1 | 1.9 | 2.73 | 5.36 | 8.8499 | 17.6996 | 23.5451 | 37.8951 | 55.4318 | 65.6256 | 76.5105 | 88.3742 | 114.3567 | 128.4942 |
| ref. inc | 450 | 855 | 1228 | 2412 | 3982 | 7964 | 10594 | 17051 | 24941 | 29528 | 32767 | 32767 | 32767 | 32767 |

#### d1

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 14418 | 12971 | 2445 | 1062 | 7053 | 9431 | 1221 | 5884 | 3760 | 5989 | 466 | 2755 | 423 | 3136 | 1049 |
| b_k | 32767 | 5193 | 654 | 654 | 583 | 1163 | 1642 | 2320 | 1642 | 924 | 519 | 583 | 368 | 368 | 207 | 184 |
| ratio (S 50) | 1 | 1.44 | 2.01 | 2.16 | 2.23 | 2.71 | 3.4899 | 3.62 | 4.27 | 4.76 | 5.63 | 5.71 | 6.1901 | 6.27 | 6.8701 | 7.09 |
| ref. inc | 450 | 648 | 905 | 972 | 1004 | 1220 | 1571 | 1629 | 1922 | 2142 | 2534 | 2570 | 2786 | 2822 | 3092 | 3191 |

#### d2

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 23921 | 1515 | 29871 | 6251 | 4533 | 3773 | 689 | 7916 | 4646 | 1428 | 2986 | 1445 | 3022 | 2233 | 1872 |
| b_k | 32767 | 4629 | 4629 | 3677 | 924 | 1036 | 654 | 368 | 292 | 463 | 328 | 260 | 146 | 260 | 73 | 65 |
| ratio (S 50) | 1 | 1.73 | 1.81 | 3.46 | 4.12 | 4.69 | 5.23 | 5.3399 | 6.63 | 7.57 | 7.8999 | 8.6197 | 8.9999 | 9.8299 | 10.4997 | 11.0996 |
| ref. inc | 450 | 779 | 815 | 1557 | 1854 | 2111 | 2354 | 2404 | 2984 | 3407 | 3556 | 3880 | 4051 | 4425 | 4726 | 4996 |

#### d3

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 22464 | 734 | 30017 | 6304 | 4449 | 4563 | 4612 | 2943 | 683 | 5355 | 3069 | 2981 | 1447 | 2221 | 1442 |
| b_k | 32767 | 10362 | 5827 | 3677 | 1642 | 368 | 654 | 260 | 823 | 368 | 260 | 368 | 146 | 260 | 82 | 46 |
| ratio (S 50) | 1 | 1.6856 | 1.7233 | 3.3019 | 3.9372 | 4.4717 | 5.0944 | 5.8114 | 6.3334 | 6.4654 | 7.522 | 8.2265 | 8.9749 | 9.3712 | 10.0064 | 10.4467 |
| ref. inc | 450 | 758 | 775 | 1485 | 1771 | 2012 | 2292 | 2614 | 2849 | 2908 | 3384 | 3701 | 4037 | 4216 | 4501 | 4699 |

#### d4

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 16384 | 18350 | 17644 | 10832 | 6978 | 6768 | 2992 | 3512 | 1896 | 2816 | 3705 | 3510 | 1421 | 2960 | 2763 |
| b_k | 32767 | 0 | 8231 | 4125 | 2068 | 1305 | 1036 | 734 | 654 | 583 | 519 | 463 | 413 | 368 | 328 | 292 |
| ratio (S 50) | 1 | 1.5 | 2.34 | 3.6 | 4.79 | 5.81 | 7.0101 | 7.6501 | 8.4701 | 8.9602 | 9.7302 | 10.8303 | 11.9904 | 12.5104 | 13.6405 | 14.7907 |
| ref. inc | 450 | 675 | 1053 | 1620 | 2156 | 2615 | 3155 | 3443 | 3812 | 4032 | 4379 | 4874 | 5396 | 5630 | 6139 | 6656 |

#### d5

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 1

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 21955 | 12754 | 12570 | 3369 | 3610 | 6170 | 6666 | 1458 | 447 | 2588 | 970 | 3668 | 3879 | 3707 | 3724 |
| b_k | 32767 | 16423 | 13045 | 10362 | 8231 | 6538 | 5193 | 4125 | 3277 | 2603 | 2068 | 1843 | 1464 | 1163 | 1036 | 924 |
| ratio (S 50) | 1 | 1.67 | 2.32 | 3.21 | 3.54 | 3.93 | 4.67 | 5.62 | 5.8701 | 5.9502 | 6.4201 | 6.6102 | 7.3501 | 8.2202 | 9.1501 | 10.19 |
| ref. inc | 450 | 752 | 1044 | 1445 | 1593 | 1769 | 2102 | 2529 | 2642 | 2678 | 2890 | 2975 | 3308 | 3700 | 4118 | 4586 |

#### d6

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 1

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 20098 | 14218 | 850 | 13439 | 457 | 8691 | 2239 | 4334 | 3029 | 2310 | 3453 | 4783 | 6020 | 288 | 1712 |
| b_k | 23197 | 4125 | 9235 | 7335 | 7335 | 7335 | 5193 | 5193 | 3676 | 3676 | 3277 | 2920 | 2920 | 2067 | 1842 | 1642 |
| ratio (S 50) | 1 | 1.6133 | 2.3134 | 2.3734 | 3.3468 | 3.3934 | 4.2935 | 4.5868 | 5.1935 | 5.6736 | 6.0736 | 6.7136 | 7.6935 | 9.1069 | 9.187 | 9.667 |
| ref. inc | 450 | 726 | 1041 | 1068 | 1506 | 1527 | 1932 | 2064 | 2337 | 2553 | 2733 | 3021 | 3462 | 4098 | 4134 | 4350 |

#### d7

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 15729 | 10406 | 9410 | 2480 | 4005 | 7570 | 1669 | 5266 | 5905 | 2563 | 2094 | 3617 | 1054 | 4827 | 3560 |
| b_k | 32767 | 11627 | 5827 | 4629 | 2320 | 1464 | 1305 | 1036 | 924 | 734 | 654 | 519 | 413 | 328 | 260 | 184 |
| ratio (S 50) | 1 | 1.48 | 1.95 | 2.51 | 2.7 | 3.03 | 3.7299 | 3.9199 | 4.5499 | 5.3698 | 5.7898 | 6.1598 | 6.8397 | 7.0597 | 8.0997 | 8.9796 |
| ref. inc | 450 | 666 | 878 | 1130 | 1215 | 1364 | 1679 | 1764 | 2048 | 2417 | 2606 | 2772 | 3078 | 3177 | 3645 | 4041 |

#### d8

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 19005 | 2074 | 11313 | 1305 | 7669 | 7119 | 3063 | 2801 | 2581 | 2755 | 3879 | 6279 | 1656 | 2866 | 2592 |
| b_k | 32767 | 10362 | 5827 | 4125 | 2920 | 2320 | 1305 | 924 | 734 | 654 | 583 | 463 | 413 | 368 | 328 | 260 |
| ratio (S 50) | 1 | 1.58 | 1.68 | 2.26 | 2.35 | 2.9 | 3.53 | 3.86 | 4.19 | 4.52 | 4.9 | 5.4801 | 6.5301 | 6.8602 | 7.4602 | 8.0503 |
| ref. inc | 450 | 711 | 756 | 1017 | 1058 | 1305 | 1589 | 1737 | 1886 | 2034 | 2205 | 2466 | 2939 | 3087 | 3357 | 3623 |

#### d9

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 9667 | 9489 | 981 | 11526 | 3312 | 4992 | 3277 | 959 | 2207 | 3906 | 3080 | 3678 | 3881 | 1690 | 2869 |
| b_k | 32767 | 5827 | 5827 | 2920 | 2603 | 1305 | 823 | 328 | 368 | 164 | 104 | 260 | 92 | 82 | 73 | 65 |
| ratio (S 50) | 1 | 1.295 | 1.67 | 1.72 | 2.325 | 2.56 | 2.95 | 3.2451 | 3.34 | 3.565 | 3.9899 | 4.365 | 4.8549 | 5.4299 | 5.71 | 6.2099 |
| ref. inc | 450 | 583 | 752 | 774 | 1046 | 1152 | 1328 | 1460 | 1503 | 1604 | 1796 | 1964 | 2185 | 2444 | 2570 | 2795 |

#### d10

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 16225 | 3617 | 12360 | 487 | 3016 | 502 | 4822 | 3234 | 4954 | 3196 | 388 | 537 | 5889 | 608 | 1037 |
| b_k | 32767 | 2920 | 10362 | 924 | 924 | 823 | 823 | 463 | 1036 | 413 | 184 | 164 | 164 | 184 | 184 | 232 |
| ratio (S 50) | 1 | 1.4951 | 1.6602 | 2.2864 | 2.3204 | 2.5339 | 2.5728 | 2.9514 | 3.2426 | 3.7329 | 4.097 | 4.1455 | 4.2134 | 4.9707 | 5.0629 | 5.2231 |
| ref. inc | 450 | 673 | 747 | 1029 | 1044 | 1140 | 1158 | 1328 | 1459 | 1680 | 1844 | 1865 | 1896 | 2237 | 2278 | 2350 |

#### d11

N = 16, Spectra mode: overtone shift (kind 1), attenuation w1 = 0

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a_k | - | 9667 | 9489 | 981 | 11526 | 3312 | 4992 | 3277 | 959 | 2207 | 3906 | 3080 | 3678 | 3881 | 1690 | 2869 |
| b_k | 32767 | 5827 | 5827 | 2603 | 2320 | 1036 | 654 | 232 | 260 | 104 | 65 | 146 | 41 | 37 | 37 | 33 |
| ratio (S 50) | 1 | 1.295 | 1.67 | 1.72 | 2.325 | 2.56 | 2.95 | 3.2451 | 3.34 | 3.565 | 3.9899 | 4.365 | 4.8549 | 5.4299 | 5.71 | 6.2099 |
| ref. inc | 450 | 583 | 752 | 774 | 1046 | 1152 | 1328 | 1460 | 1503 | 1604 | 1796 | 1964 | 2185 | 2444 | 2570 | 2795 |

## 10. Test expectations

- H2, Pitch 120, Spectra 50: increments 450, 900, 1350 ... 7200 (exact multiples of 450).
- Every wave, Pitch 120, Spectra 50: the "ref. inc" row of section 9.
- P2, Pitch 120: partials 11 to 15 clamp at 32767.
- H2 Spectra 0: ratios 1, 1.671, 2.232, 2.609, 2.832, 2.933, 2.939, 2.876 ... (the series folds back); Spectra 99: 1, 2.275, 3.725, 5.478 ... 87.71.
- d1 Spectra 0: partial 1 at 0.340, Spectra 99: 5.929 (overtones moved by -50 and +49 quarter tones).
- Open count K as listed in section 4.
- Punch L3, v = 32767, hit into silence, b_0 = 32767: 2P + D = 1.5 (target p v^2 + b_0 v/2, below the cap 3.0), punch share 2/3, so 2P = 1.0 and D = 0.5.
- H1 with any generator output: identical renders (J = 0).
- Decay 25, Timbre 0, Timb Dec 0: partials 1 and up hit the floor 205, about 85 ms T60, while the fundamental rings 0.85 s.
- Generator forced to r = 0: S_k = b_k for k <= K.
- A hit with block exponent 15 or 16 (16: fully decayed channel) gets the full random depth; n = 0 gets none.

## 11. Remaining gaps

- The lowest bit of mul32x16 and divf results rests on documented instruction behaviour (tone-common G-C1).
