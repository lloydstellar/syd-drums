# Tone models: analog family (A1 to A6)

Shared behaviour (pitch, bend, punch, decay, Dec Lo, retrigger basics, sine table, random generator) is in [tone-common.md](tone-common.md). This file uses its notation.

## 1. Overview

| Wave | What it is |
|---|---|
| A1 | one sine from the interpolated table; no filter |
| A2 | two triangles (second one detuned by Spectra), saturated, through the timbre lowpass |
| A3 | two saws, through the timbre lowpass |
| A4 | two squares, through the timbre lowpass |
| A5 | two slightly asymmetric squares, timbre lowpass, then a two-section highpass that tracks the pitch |
| A6 | one pulse with Spectra setting the width, through the timbre lowpass |

The saw, square and pulse edges and the triangle corners carry a small correction that reduces aliasing (a two-sample quadratic correction, section 4). A1 to A6 update their amplitude envelope and timbre filter coefficient every 2 samples (Fs/2).

## 2. Controls per wave

| Wave | Spectra | Timbre | Timb Env | Timb Dec | Unused (grey out) |
|---|---|---|---|---|---|
| A1 | - | - | - | - | Spectra, Timbre, Timb Env, Timb Dec |
| A2 to A5 | Detune: pitch of oscillator 2, off at 50 | Filter: lowpass opening | Filter env: velocity-scaled sweep depth | Filter decay | none |
| A6 | Pulse width: 50 % at 0, 25 % at 50, 0.5 % at 99 | Filter | Filter env | Filter decay | none |

Punch L1 to L3, PUP and Pdn work on all six waves.

## 3. Oscillators and detune

Oscillator 0 runs at inc0 (tone-common 3.3, so it follows bend and pitch punch). For A2 to A5, oscillator 1 runs at

    inc1 = min(inc0 * Detune(Spectra) / 4096, 32767)

with the integer table

    Detune(s) = min( round(4096 * R(s)), 32767 )
    R(s) = 2^(s/12) / 8          for s <= 35   (semitone steps, -36 to -1 semitones)
           2^((s - 50)/180)      for 35 <= s <= 50  (fine, -100 to 0 cents)
           2^((s - 50)/168)      for 50 <= s <= 64  (fine, 0 to +100 cents)
           2^((s - 63)/12)       for s >= 64   (semitone steps, +1 to +36 semitones)

The pieces meet at s = 35 and s = 64. This regenerates the original table exactly after rounding. Values: s = 0: 512 (1/8), 12: 1024, 24: 2048, 35: 3866, 49: 4080, 50: 4096, 51: 4113, 64: 4340, 75: 8192, 99: 32767. Display suggestion: semitones and cents, for example "-36 st", "-6.7 ct", "+12 st".

**Mix of the two oscillators.** A mix weight m (weight of oscillator 0) has the target 1.0 at Spectra 50 (oscillator 1 off) and 0.5 at every other Spectra value. Every 16 samples, m = m + (target - m) / 128. The research notes give 43 ms as its time constant; 1/128 per 16 samples works out to 53.8 ms (gap G-A2).

A1 and A6 have one oscillator.

## 4. Waveforms

Notation: phi is the oscillator phase as a signed ramp in [-1, 1) (tone-common 1); Delta = 2 * inc / 65536 is the phase step per sample in the same units.

**Saw.** saw(phi) = phi + 1 wrapped into [-1, 1): it ramps up and drops from +1 to -1 where phi crosses 0.

**Edge correction (A3, A4, A5, A6).** Near each drop, for |phi_d| < 2 * Delta where phi_d is the phase distance to the drop, with t = phi_d / (2 * Delta):

    saw = saw - sign(saw) * (1 - |t|)^2

This is a quadratic polyBLEP spread over two samples on each side of the edge. Each saw read (including the shifted reads used for squares and pulses) gets its own correction.

**Triangle (A2).** tri = |phi| - 0.5 (range -0.5..+0.5). Near the two corners (phi = 0 and phi = -1/+1), a correction of (1 - |t|)^2 * Delta is added with t = (distance to the corner) / (4 * Delta), rounding the corner off (positive at the lower corner, negative at the upper corner; the sign convention is gap G-A3).

**Square (A4).** sq = saw(phi + 1) - saw(phi): the saw read half a period later minus the saw (both corrected), giving +1/-1 at 50 % duty.

**Asymmetric square (A5).** As A4 but the second read is offset by 0.5181 of a period for oscillator 0 and 0.5244 for oscillator 1 (assignment to the oscillators: gap G-A4).

**Pulse (A6).** pulse = saw(phi + 2 * PW) - saw(phi) with PW = (100 - Spectra) * 0.005 of a period (in phase units, PW * 65536). Width 50 % at Spectra 0, 25 % at 50, 0.5 % at 99. The width is not modulated by any envelope.

**Sine (A1).** Interpolated table read (tone-common 13).

## 5. Timbre lowpass (A2 to A6)

Four identical one-pole lowpass sections in series, each y = y + g * (x - y), that is y = (1 - g) * y + g * x, with g in Q15. Every Fs/2 tick:

    g = min(1.0, lin2(Timbre) + K(Pitch) + E_t * lin2(Timb Env))

- **K(Pitch)** is a key-tracking term from the Pitch parameter (raw 0..255, not the played note in chromatic mode). Fitted formula: K = h / (1 + (h / 38500)^1.3)^(1/1.3) / 32768 with h = 44 * 2^(Pitch/24). Maximum error 245/32768 against the original table (gap G-A5). Examples: Pitch 0: 0.0013, Pitch 120: 0.0425, Pitch 255: 0.876.
- **E_t** is the timbre envelope (tone-common 6) with an extra attack: on a hit its target is v (or E_t + v/4 if softer), and it rises linearly to that target in 1.0 ms before it starts decaying with the Timb Dec curve. A3 has no rise: E_t jumps to the target.
- Cutoff of one section: fc = -ln(1 - g) * Fs / (2 * pi). g = 1.0 passes the signal unchanged (all four sections bypassed in effect).

Each section's state saturates at 16 bits (+-1.0), except A3, which keeps 32-bit states.

## 6. Amplitude

**A2 to A6.** Two envelope values: D (body) and P (punch). At a hit, D0 = v, or D_now + v/4 if v < D_now (saturating at 1.0); P0 = D0 * Pamt. The gain applied to the signal is A = 2P + D. D decays with E or L, P linearly (tone-common 5).

**A1.** The sine merge of tone-common 8 with N = v/2 + Pamt * v^2 and cap 1 + 2 * Pamt. The new amplitude splits into a punch share q = Pamt * v^2 / (Pamt * v^2 + v/2), which falls linearly to zero in the punch time, and a body share (1 - q) that follows the E or L decay.

## 7. Output per wave

m is the mix weight (section 3), A the amplitude (section 6), G the Mix tone gain, LP4 the timbre lowpass, sat a clip to +-1.0. Constants: 0.7071 is a Q15 multiply (23170), "x 4" a left shift with saturation.

| Wave | Output y |
|---|---|
| A1 | sin(phase0) * A * G |
| A2 | LP4( sat(2 * ((1 - m) * tri1 + m * tri0)) * A/4 ) * 0.7071 * 4 * G |
| A3 | LP4( (m * saw0 + (1 - m) * saw1) * A/8 ) * 4 * G |
| A4 | LP4( (m * sq0 + (1 - m) * sq1) * A/8 ) * 0.7071 * 4 * G |
| A5 | HP2( 4 * LP4( (m * sq0 + (1 - m) * sq1) * A/16 ) ) * 2 * G |
| A6 | LP4( pulse * A/8 ) * 0.7071 * 4 * G |

Saturation to 16 bits (+-1.0) happens at the A2 "x 2" mix, at every LP section state (not A3), and at the A5 "x 4" before the highpass.

**A5 highpass HP2.** Two identical one-pole highpass sections in series:

    y[n] = C * (x[n] - x[n-1]) + Dd * y[n-1]
    C  = 1 - 4 * f/Fs
    Dd = (2 - w - C) * C,   w = 6.4 * f/Fs + (10.96 * f/Fs)^4

f is the oscillator frequency, so the cutoff sits near the played pitch and the fundamental is thinned out. Which frequency (inc0 with or without bend) and how often C and Dd are recomputed is gap G-A6.

## 8. Retrigger

Common rules in tone-common 8. Per wave:

- **A2, A3**: if the new amplitude is larger than the remaining one, the oscillator phase is moved so that the current waveform value is scaled by old/new, which keeps the output continuous. From silence the oscillator starts at its zero crossing (A3: the middle of the ramp; A2: the rising zero crossing).
- **A4, A5**: phases run on freely.
- **A6**: the phase is reset to 0 only if the remaining amplitude is below 4160/32768 (about 0.127); otherwise it continues.
- **A1**: sine merge (section 6).

The timbre envelope follows the soft re-hit rule (E_t + v/4).

## 9. Test expectations

- A1, Pitch 120, Bend 50, Punch OFF: inc0 = 450, 261.52 Hz, constant. Pitch 138: inc0 = 757, 439.93 Hz.
- A1 at MIDI velocity 127, Punch OFF: first peak 0.5 * 0.9922 = 0.496 of full scale (times G).
- A3, Pitch 120, Spectra 0: oscillator 1 at 450 * 512 / 4096 = 56.25, three octaves down. Spectra 75: 900 (octave up). Spectra 99: 3600 (or 3599 depending on rounding, gap G-A1).
- A2 to A5 at Spectra 50: after the mix weight has settled, only oscillator 0 is heard.
- A6, Spectra 50: pulse high for 25 % of each period.
- Timbre 50: g = 1.0, the lowpass is transparent.
- Decay 25, type E, full velocity: body T60 about 0.85 s; type L: reaches zero after about 0.50 s.
- Bend raw 100, any Bend Time, full velocity: inc0 clamps at 32767 on the first pitch update.
- PUP, Pitch 120, MIDI velocity 127 (v = 0.9922, v^4 = 0.969): inc0 = 886 for the first period (rounded to 32-sample blocks), then 450. At v = 1.0 it would be 900, one octave up.

## 10. Exactness gaps

- **G-A1** Rounding of inc1 = inc0 * Detune / 4096 and its clamp.
- **G-A2** Mix smoother: time constant stated as 43 ms, but 1/128 per 16 samples gives 53.8 ms. The exact step, the rounding, and whether m only moves when Spectra crosses 50 need checking.
- **G-A3** Triangle corner correction: exact window (the 4 * Delta divisor), sign convention, fixed-point form.
- **G-A4** A5 pulse offsets 0.5181 / 0.5244: exact 16-bit values and which oscillator gets which.
- **G-A5** K(Pitch): the formula is a fit, maximum error 245/32768. The exact table is needed for bit-exact filter output.
- **G-A6** A5 highpass: coefficient computation in fixed point, update rate, which frequency it tracks.
- **G-A7** Edge correction (polyBLEP) in fixed point: the division phi_d / (2 * Delta), the squaring, the rounding.
- **G-A8** Timbre envelope rise: step size and rounding of the 1.0 ms linear rise (19 ticks at Fs/2).
- **G-A9** "Remaining amplitude" in the A2/A3/A6 retrigger tests: D, or 2P + D; and how the A2/A3 phase shift is computed in integers.
- **G-A10** Gain staging: the order of the multiplications by m, A and the constants, and where each result is rounded.
