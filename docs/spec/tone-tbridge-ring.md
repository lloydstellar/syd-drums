# Tone models: T-bridge and ring (t1, r1, r2)

Shared behaviour is in [tone-common.md](tone-common.md); the timbre lowpass used by r1/r2 is defined in [tone-analog.md](tone-analog.md) section 5.

## 1. Overview

| Wave | What it is |
|---|---|
| t1 | two sines that each start an octave high and drop to their pitch within one period, like an analog T-bridge drum circuit; Timbre crossfades between them |
| r1 | ten sine partials at inharmonic ratios, ring-modulated by a sine and mixed with half the dry sum, through the timbre lowpass |
| r2 | the same with a different, steeper partial set |

## 2. Controls per wave

| Wave | Spectra | Timbre | Timb Env | Timb Dec | Unused |
|---|---|---|---|---|---|
| t1 | Osc 2 pitch: 0.473x at 0, 2x at 50, 8.23x at 99 | Osc mix: from oscillator 1 to oscillator 2 | Mix velocity: harder hits move the mix towards oscillator 2 | Osc 2 decay: decay time of oscillator 2 relative to oscillator 1 | none |
| r1, r2 | Mod pitch: modulator 0.473x at 0, 2x at 50, 8.23x at 99 | Filter | Filter env | Filter decay | none |

All punch modes work on all three waves.

## 3. The Spectra pitch curve shared by t1 and r1/r2

Both use the "octave above, transposed by Spectra" ratio

    ratio(s) = 2 * (1 + Shift(s) / 1024),   Shift(s) = round(1024 * (2^((s - 50)/24) - 1))

Shift is exact (it regenerates the original table): s = 0: -782, 25: -527, 50: 0, 75: 1084, 99: 3192. Spectra moves the second oscillator (t1) or the modulator (r1/r2) in quarter-tone steps over -3 to +2 octaves around the octave.

The same function sets the upper partial of H1 (tone-partials.md 3), which also has the same ratios. The research notes give the t1/r1/r2 increment only as "about ratio(s) times the base path"; the H1 formula, inc = (inc0 + b * 32767/32768) * (1 + Shift/1024), is the likely exact form (gap G-T1). Under that form a bend moves the second oscillator by half as many octaves as the fundamental.

## 4. t1

**Oscillators.** Two sines from the interpolated table. Oscillator 0 runs at inc0 * (1 + m0(t)), oscillator 1 at inc1 * (1 + m1(t)), with inc1 from section 3.

**Pitch drop.** m_k = 1 at every hit (both oscillators start one octave above their pitch, also on a retrigger). Then every sample

    m_k = m_k * exp(-8.29 / P_k)

where P_k = 65536 / inc_k is the period of oscillator k in samples, recomputed every 16 samples. So m_k falls by a factor e^-8.3 (about 1/4000) per period: the drop is over within the first cycle, and lasts longer for low pitches.

**Hit amplitudes.** The Timbre crossfade position

    k = round(50 * (lin(Timbre) + lin(Timb Env) * v)),   k = 0..100

selects two weights (w0(k), w1(k)) from a crossfade curve going from oscillator 0 only (k = 0) to oscillator 1. Oscillator 0 gets the strike w0 * v/2 + Pamt * v^2, of which Pamt * v^2 is the punch share; oscillator 1 gets w1 * v/2. The shape of the crossfade curve is not in the research notes (gap G-T2).

**Envelopes** (Fs/2). Oscillator 0 has a punch part P and a body D0, oscillator 1 a body D1. Each body is held for two periods of its oscillator after the hit (counted in Fs/2 ticks from the period length) and only then starts to decay. D0 decays with Decay (E or L, with Dec Lo). D1 decays with the same setting scaled by Timb Dec: oscillator 2's decay time is r times that of oscillator 1, with r = 0.004 for Timb Dec 0 to 12, 0.477 at 25 and 1.0 at 50 (curve in between: gap G-T3).

**Output.**

    y = ( sin(phase0) * (2P + D0) + sin(phase1) * D1 ) / 2 * G

**Retrigger.** Oscillator 0 uses the sine merge (tone-common 8, divisor 2, cap 1 + 2 * Pamt); both m_k restart at 1; the hold restarts. How oscillator 1's amplitude is merged is gap G-T4.

## 5. r1, r2

**Partials.** Ten sines, read from the table without interpolation. Partial k runs at inc0 times its ratio, each clamped to 32767 (so high partials stop rising at high pitch and alias):

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|---|
| r1 | 1 | 1.48 | 2.291 | 3.32 | 5.10 | 7.50 | 11.45 | 16.95 | 25.70 | 38.00 |
| r2 | 1 | 2 | 4 | 8 | 13 | 19 | 26 | 34 | 43.5 | 54 |

The ratios are model parameters. Their integer form and the way the increments are derived from inc0 are gap G-T5.

**Modulator.** One sine at inc0 * ratio(Spectra) (section 3). Interpolated or not: gap G-T5.

**Amplitudes.** Each partial has its own body D_k. The punch part P is added twice to partials 0 and 1 (gain 2P + D_k), not to the others. Strike of partial k at a hit: w_k * v/2, with the per-hit random weight

    w_0 = 1
    w_1 = min(1, 1 + U_1 * (1 - 2^-n) / 2)
    w_k = min(1, 1 + U_k * (1 - 2^-n))     for k = 2..9

U_k from the channel's generator (tone-common 11), one draw per partial 1..9 in order, n the block-exponent count at the hit. Because of the min, the variation only ever lowers a partial (by up to 50 % for partial 1 and up to 100 % for the others after a long silence).

All r1/r2 envelopes, including the timbre envelope, update at Fs/4 with the Fs/2 step sizes, so their times are twice those of tone-common 5 and 6 (stated for punch and timbre envelope; for the body see gap G-C10).

**Signal.**

    x = (sum over k of sin(phase_k) * gain_k) / 16
    yr = x * (0.5 + sin(phase_mod))          ring modulation plus half the dry sum
    y = LP4(2 * yr) * 2 * G

LP4 is the timbre lowpass of tone-analog.md section 5 (coefficient g from Timbre, K(Pitch), timbre envelope times Timb Env), with 16-bit saturating states.

**Retrigger.** Partial 0 uses the sine merge with divisor 2 and cap 1 + 2 * Pamt; partials 1 to 9 use divisor 1 and cap 1.0 (tone-common 8).

## 6. Test expectations

- t1, Pitch 120, Spectra 50: oscillator 1 settles at about inc 900 (2x); Spectra 0 at about 213, Spectra 99 at about 3705 (using the H1 form of section 3).
- t1 hit: oscillator 0 starts at about 523 Hz (Pitch 120) and is within 0.03 % of 261.5 Hz one period later.
- t1, Timbre 0, Timb Env 0: k = 0, only oscillator 0 sounds.
- r2, Pitch 120: partial increments about 450, 900, 1800, 3600, 5850, 8550, 11700, 15300, 19575, 24300; from Pitch raw 131 (65.5, inc0 = 619) partial 9 clamps at 32767.
- r1/r2, Spectra 50: modulator at twice the fundamental.
- r1, Decay 25, L1: the punch part lasts about 84 ms (twice the 42 ms of tone-common 5.2).
- r1/r2 with the generator forced to U = 0: all partials at w = 1.

## 7. Exactness gaps

- **G-T1** Exact increment formula of t1 oscillator 1 and the r1/r2 modulator (the H1 form is a proposal).
- **G-T2** t1 crossfade curve (w0, w1) over k = 0..100: unknown. Without it t1 cannot match.
- **G-T3** t1 oscillator 2 decay scale r(Timb Dec): only three anchor values; and whether "time ratio r" means the decay parameter or the rate is scaled (the notes say "decay-time ratio 1/r"; this spec reads it as oscillator 2 ringing shorter by r).
- **G-T4** t1: retrigger rule for oscillator 1, the hold counter in ticks, the fixed-point form of m_k and of exp(-8.29 / P_k).
- **G-T5** r1/r2: integer form of the partial ratios, how increments are derived (chained like the partial bank or direct multiples), whether the modulator is interpolated.
- **G-T6** r1/r2: number of random draws per hit (assumed 9) and the first hit after engine reset (value of n).
- **G-T7** r1/r2 scaling: the /16 sum, the 0.5 offset and the "x 2" stages in fixed point, and where saturation applies.
