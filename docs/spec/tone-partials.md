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

Update rates: increments every 32 samples, amplitude decay every 4 samples (H1: every 2), oscillators every sample.

## 2. Controls

| Waves | Spectra | Timbre | Timb Env | Timb Dec | Unused |
|---|---|---|---|---|---|
| H1 | Partial pitch: upper partial 0.47x (0), 2x (50), 8.2x (99) | Partials: number of partials struck at full level | Brightness: velocity-dependent level of the partials above that number | Upper decay: how much faster each further partial dies | none |
| H2 to H7 | Stretch: compresses (below 50) or stretches (above 50) the series | Partials | Brightness | Upper decay | none |
| P1 to P4, d1 to d11 | Overtone tune: moves all overtones against the fixed fundamental (head against body), -50 to +49 quarter tones | Partials | Brightness | Upper decay | none |

All punch modes work. In short: Timbre picks how many partials keep their full strike level and the long body decay, Timb Env makes the partials above them brighter with velocity, and Timb Dec sets how much shorter each further partial rings.

## 3. Frequencies

Inputs: base increment b (tone-common 3.2), bend depth B and envelope e_b (3.4, 3.5), pitch punch (3.6), Spectra s, and the wave's frequency steps a_k (Q15 fractions, section 9).

**Spectra terms.** Each wave has one of two Spectra modes:

- Overtone shift (H1, P, d waves): s1 = Shift(s) / 1024 with Shift(s) = round(1024 * (2^((s - 50)/24) - 1)) (exact; the same function as tone-tbridge-ring.md section 3). t2 = 0.
- Stretch (H2 to H7): s1 = 0 and

      t2 = x + x^2, x = min((s - 50) * 655/8, 4095) / 32768     for s >= 50
      t2 = -107.75 * (50 - s) / 32768                            for s < 50

  t2 runs from -0.164 (Spectra 0) to +0.137 (Spectra 99).

**Increments**, recomputed every 32 samples:

    f0    = b * (1 + B * e_b)
    g0    = max(0, f0 * (1 + P_p * v^4))       (punch factor only while the pitch punch is active)
    inc_0 = g0
    u_1   = (g0 + b * a_1) * (1 + s1),         inc_1 = u_1 * (1 + t2)
    u_k   = u_(k-1) * (1 + t2 + a_k),          inc_k = u_k * (1 + t2)      for k = 2..N-1
    every inc_k clamped to 0..32767

Without bend and punch the ratios are

    r_1 = (1 + a_1)(1 + s1)(1 + t2)
    r_k = (1 + a_1)(1 + s1) * product over j = 2..k of (1 + t2 + a_j) * (1 + t2)

The overtone-shift waves keep the fundamental and transpose the whole overtone set by s1. The stretch waves bend the harmonic series. Note that bend and pitch punch move partial 1 by an added amount (g0 + b * a_1) and the higher partials with it, so a bend slightly changes the interval between the fundamental and the overtones. This is how the original behaves.

High partials clamp at 32767 at high pitch (P2 partials 11 to 15 already do at Pitch 120) and then all sit at Fs/2.

**Oscillators.** 16-bit phases. Partial 0 and both H1 partials read the sine table with interpolation; all other partials read it truncated (tone-common 13). Keep this for the same aliasing.

The research notes say "each line rounds to an integer", but that does not reproduce the reference increments listed in section 9 (gap G-P1).

## 4. Strike amplitudes

Inputs: velocity v, Timbre t, Timb Env te, the wave's strike amplitudes b_k (Q15, section 9).

1. **Open count** K = round(floor(655.36 * t) * (N - 1) / 32768). For N = 16 this is about 0.3 * t: Timbre 0: 0, 5: 1, 10: 3, 15: 4, 20: 6, 25: 8, 30: 9, 35: 10, 40: 12, 45: 13, 50: 15. Timbre 25 is an exact tie (7.5; 6.5 for P4; 0.5 for H1): see gap G-P4.
2. **Partials up to K**: S_0 = b_0 (partial 0 is never varied); S_k = b_k * (1 + j_k) for k = 1..K.
3. **Partials above K** (brightness): tv = v * min(te/50, 1).
   - tv > 0.25: idx = round((tv - 0.25) * 4/3 * 127) (0..127), rho = 2^((idx - 64)/64) for idx <= 64, else 2^((idx - 64)/256) (rho from 0.5 to 1.185). S_k = b_k * rho^(k - K) * (1 + j_k).
   - tv <= 0.25: S_k = b_k * (4 * tv)^2 * rho0^(k - K) * (1 + j_k), rho0 = 0.501.
   So soft hits or low Timb Env roll the upper partials off by up to 6 dB per partial, hard hits with high Timb Env lift them by up to 1.5 dB per partial.
4. **Random variation**: j_k = J_k * U_k with U_k from the channel's generator (tone-common 11), one draw per partial k = 1..N-1 in order on every hit. J_1 = J/2, J_k = J for k >= 2, J = 1 - 2^-(n mod 16), n = block-exponent count at the hit. A hit into a decayed channel gets up to +-100 % random level per partial (partial 1: +-50 %), a fast retrigger almost none. H1: J = 0, but the N - 1 values are still drawn.

**Starting amplitudes** of a hit into silence:

- Partials k >= 1: A_k = S_k * v/2.
- Partial 0: total A_0 = min(P * v^2 + S_0 * v/2, S_0 + 2P), P = Pamt (tone-common 5.1). Punch part A_p = A_0 * P v^2 / (P v^2 + S_0 v/2), body part A_b = A_0 - A_p.

These start values g_k are also the reference for the linear decay.

## 5. Decay

Inputs: Decay d, Dec Lo dl (on or OFF), Decay type, open count K, Timb Dec td, velocity v.

**Per-partial time parameters.** T0 = DecayParam(d), R0 = LinRate(d) (tone-common 5.3, 5.4); with Dec Lo on, TL = DecayParam(dl), RL = LinRate(dl). q = UpperDecay(td), a factor applied per partial above K: 1/64 at Timb Dec 0, 0.47 at 15, 0.83 at 25, 1.0 at 50 (gap G-P7).

| Partial | T_k | R_k |
|---|---|---|
| 0 (body) | T0 | R0 |
| 1..K | max(T0, 205) | min(R0, 9021634) |
| k > K | max(T0 * q^(k - K), 205) | min(R0 * q^-(k - K), 9021634) |
| H1 partial 1 | max(T0 * q^4, 205) | min(R0/2 * q^-4, 9021634) |
| H1 partial 0 | T0 | R0/2 |

Timbre does not enter H1's decay. The Dec Lo values TL_k and RL_k follow the same table. The floor of 205 sets the shortest decay any upper partial can have; partial 0 has no floor.

**Dec Lo weights** (fixed at the hit): w_dec = ((v - 0.25)/0.75)^2 for v > 0.25, else 0; w_lo = 1 - w_dec. Dec Lo OFF: w_dec = 1, w_lo = 0.

**Updates** every 4 samples (H1: every 2):

- Type E: A_k = A_k * (1 - c_k/65536), c_k = ExpCoef(j), j = (w_dec * T_k + w_lo * TL_k) / 64 (H1: / 32).
- Type L: A_k = max(0, A_k - g_k * (w_dec * R_k + w_lo * RL_k) / 2^31).
- Punch part (always linear): A_p = max(0, A_p - A_p(0) * PunchRate(d) / 2^31) (H1: PunchRate/2 per 2-sample update). Same times as tone-common 5.2.

Body times at full velocity are those of tone-common 5.3 and 5.4 (E, Decay 0: 14 ms).

## 6. Output

    y = G * 2^-w1 * ( (A_p + A_b) * sin(phase_0) + sum over k = 1..N-1 of A_k * sin(phase_k) )

Amplitudes as fractions of Q15 full scale, y as a fraction of the 32-bit channel word. w1 per wave (section 9): 0 for H1, P3 and d1 to d4, d7 to d11; 1 for d5, d6, P1, P2, P4; 2 for H2 to H7.

## 7. Retrigger

Nothing is reset. Each partial merges its new strike N = S_k * v/2 (at phase 0) into its ringing sine (tone-common 8):

- Partials 0 and 1 use the angle divisor 4 (for theta in (-pi, pi], |cos(|theta|/4)|) and skip the branch fix when the old amplitude is at most 260/32768.
- Partials 2 and up use divisor 2.
- Caps: 1.0 for k >= 1; the total of partial 0 is capped at S_0 + 2P.
- Partial 0's punch share is recomputed from the new strike.
- The new amplitudes become the new start values g_k (linear decays restart from them), and the decay coefficients are recomputed with the new velocity's Dec Lo weights and the current K and q.
- New random values are drawn (N - 1 of them) with J from the current block-exponent count.

## 8. The extra waves d10 and d11

The original has two complete partial-bank waves (codes 19 and 20) that its panel skips. Syd Drums offers them after the 38 originals (decision 10).

- **Code 19** has its own inharmonic mode set: first overtone at 1.495, dense pairs at 2.286/2.320 and 2.534/2.573, top mode at 5.22. All 16 modes lie within 5.22 times the fundamental, the most compact set of all drum heads (d1 to d9 reach 6.2 to 14.8).
- **Code 20** has exactly the frequency steps of d9, with a darker strike: partials 3 to 15 are 1 dB (partials 3, 4) to 7 dB (partial 12) quieter than in d9.

Both use the overtone-shift Spectra mode and attenuation 0, like the d waves.

**Proposed names: d10 (code 19) and d11 (code 20).** They are drum-head waves in every respect (same model, same Spectra mode, same output level as d1 to d9, and code 20 is a variant of d9), so the d prefix tells users what to expect and puts them next to the other heads in their mind. Names like X1/X2 would suggest a separate engine, which they are not. The original never displays these codes, so there is no clash. Program files keep storing the codes 19 and 20.

## 9. Per-wave data

For each wave: a_k are the frequency steps (Q15, section 3), b_k the strike amplitudes (Q15, section 4), the ratio at Spectra 50 follows from the a_k, and "ref. inc" is the increment the reference produces at Pitch 120, Spectra 50, no bend, no punch (a test vector for gap G-P1). Values are model parameters of the partial bank.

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
- d1, Pitch 120, Spectra 50: the "ref. inc" row of section 9 (450, 648, 905, 972, 1004 ...).
- P2, Pitch 120: partials 11 to 15 clamp at 32767.
- H2 Spectra 0: ratios 1, 1.671, 2.232, 2.609, 2.832, 2.933, 2.939, 2.876 ... (the series folds back); Spectra 99: 1, 2.275, 3.725, 5.478 ... 87.71.
- d1 Spectra 0: partial 1 at 0.340, Spectra 99: 5.929 (overtones moved by -50 and +49 quarter tones).
- Open count K for N = 16 as listed in section 4.
- Punch L3, v = 1.0, hit into silence, b_0 = 1.0: A_0 = 1.5, punch part 1.0, body part 0.5.
- H1 with any generator output: identical renders (no random variation).
- Decay 25, Timbre 0, Timb Dec 0: partials 1 and up hit the floor T = 205, about 85 ms T60, while the fundamental rings 0.85 s.
- Generator forced to U = 0: S_k = b_k for k <= K.

## 11. Exactness gaps

- **G-P1** Increment chain arithmetic. The research notes say each line of section 3 rounds to an integer. Checked against the 336 reference increments in section 9: rounding every line to the nearest integer misses 170 of them; carrying full precision and rounding only the final increments misses 91 (by 1 to 2 units, mostly in high partials of H4, H6, H7, for example H6 partial 15: 14514 against 14512). The exact fixed-point form of u_k (word width, fraction bits, rounding) is needed.
- **G-P2** Base increment: stated as round(...) to within 0.5; ties need checking.
- **G-P3** Stretch term t2: rounding of (s - 50) * 655/8, of x^2 and of 107.75 * (50 - s).
- **G-P4** Open count: the tie at Timbre 25, and the Timbre 50 value of floor(655.36 * t) (32768 does not fit in Q15).
- **G-P5** Brightness rolloff: the Q format of rho (it exceeds 1.0), rho0 = 0.501 against 2^-1, and how rho^(k - K) is formed (repeated multiplication and its rounding).
- **G-P6** Random variation: with J = 1 - 2^-(n mod 16), a fully decayed channel (n = 16) gets J = 0, which contradicts the notes' "a hit into silence gets up to +-100 %". Which is right decides the statistics. Also unknown: n for the first hit after engine reset, and the Q15 form of j_k.
- **G-P7** UpperDecay(td): three anchor values only.
- **G-P8** How q^(k - K) and q^-(k - K) are formed and rounded; whether the floor 205 and cap 9021634 apply before or after the Dec Lo mix.
- **G-P9** Amplitude arithmetic: Q15 amplitudes with the block exponent (tone-common G-C11). A float version of this section stays within 0.23 dB (median) and 5 dB (worst, on small partials) of the reference envelopes; matching sample by sample needs the fixed-point details.
- **G-P10** Output: summation width, saturation, rounding of the 2^-w1 shift.
- **G-P11** Retrigger arithmetic for the merge (tone-common G-C12), including the "folded" cosine for partials 0 and 1.
