# Tone models: FM (F1 to F6, C3)

Shared behaviour is in [tone-common.md](tone-common.md). Two structures:

- **Chain** (F1, F5, F6): three sine operators in series, operator 1 modulates operator 2, operator 2 modulates the carrier.
- **Stack** (F2, F3, F4, C3): three independent two-operator voices (modulator into carrier) at different tunings, sharing one modulation index.

The modulation is applied to the **frequency** (the phase increment), not to the phase. At full index the peak deviation is Fs/2, so these waves fold over and alias by design.

## 1. Controls per wave

| Wave | Spectra | Timbre | Timb Env | Timb Dec | Unused |
|---|---|---|---|---|---|
| F1, F5, F6 | FM ratio | FM amount | FM env: velocity-scaled index sweep | FM decay | none |
| F2, F3, C3 | FM ratio | FM amount | FM env | FM decay | none |
| F4 | Spread: detuning of voices 2 and 3 | FM amount | FM env | FM decay | none |

All punch modes work. Bend works; only C3 limits upward bends (section 6).

## 2. Common pieces

**Pitch.** F1 to F6 use the base increment b of tone-common 3.2 (first formula); C3 has its own pitch curve, f = 329.63 * 2^(i/64) Hz (64 steps per octave, i = 0 is E4). All operators follow inc0, the bent and punched fundamental of tone-common 3.3.

**FM ratio.** rho(s) = Ratio(s) / 1024 with

    Ratio(s) = round(1024 * 2^((s - 50)/12))

(semitone steps, Spectra 50 = 1:1). Values: s = 0: 57 (0.0557), 38: 512 (0.5), 50: 1024, 62: 2048, 99: 17358 (16.95). This regenerates the original table. Display suggestion: the ratio with three decimals.

**Index.** Tl = lin2(Timbre), TEl = lin2(Timb Env) (tone-common 7), e = the timbre envelope (tone-common 6, Fs/2, T60 7 ms at Timb Dec 0, 0.42 s at 25, 5.9 s at 50). An index I in Q15 turns into a frequency deviation of I * Fs/2, that is an increment term I * 32768 * sin(modulator). Whether Tl + e * TEl saturates at 1.0 is gap G-F3.

**Operators.** Each operator is a 16-bit phase accumulator. Carriers read the sine table with interpolation, modulators without (tone-common 13). Operator phases run freely; only a carrier's phase is changed, and only at a hit (section 5).

**Carrier amplitude at a hit.** For each carrier:

    T    = (p * v^2 + w * v/2) / 4        target; p = Pamt (0, 0.2063, 0.5, 1.0 for OFF, L1, L2, L3; PUP and Pdn give 0)
                                           w = 1 for the chain, the voice weight (normally 0.5) for the stack
    W    = sine merge of T into the ringing carrier (tone-common 8, divisor 4), cap Mmax = (w + 2p) / 4
    q    = p * v^2 / (p * v^2 + w * v/2)  punch share

The level then splits into a punch part q * W, falling linearly to zero in the punch time (tone-common 5.2), and a body part (1 - q) * W following the E or L decay with Dec Lo (tone-common 5.3 to 5.5), updated at Fs/2:

    carrier_out = sin(carrier phase) * W * ( q * max(0, 1 - t/Tp) + (1 - q) * d(t) )

A hit on a silent voice gives W = T and starts the carrier at phase 0.

## 3. Chain: F1, F5, F6

Per sample, in increments (all products of an index and a sine are Q15 * Q15 into an increment, deviation 32768 = Fs/2):

    inc_op1 = r1 * inc0
    inc_op2 = r2 * inc0 + (I1 + e * I1e) * 32768 * sin(phase_op1)
    inc_car = inc0      + (I2 + e * I2e) * 32768 * HP( sin(phase_op2) )

HP is a DC blocker on operator 2's output, so the carrier's average pitch stays put:

    HP(z) = 0.99197 * (1 - z^-1) / (1 - 0.98395 * z^-1)      (corner about 97 Hz)

The nearest Q15 values are 32505 and 32242 (gap G-F4).

| Wave | r1 | r2 | I1, I1e | I2, I2e |
|---|---|---|---|---|
| F1 | 0 (operator 1 silent) | rho | 0, 0 | Tl, TEl |
| F5 | rho | 2047/1024 (fixed) | Tl/4, TEl/4 | Tl, TEl |
| F6 | 1.5 * rho | rho | Tl/4, TEl/4 | Tl, TEl |

Ratios are in units of 1/1024. F1 is plain two-operator FM; F5 adds a modulator on a fixed 2:1 operator; F6 has the first modulator at 1.5 times the second.

    y = 2 * G * carrier_out          (w = 1)

A full-velocity hit without punch peaks at 2 * (1/2)/4 = 0.25 of full scale.

## 4. Stack: F2, F3, F4, C3

Three voices k = 0, 1, 2, each with its own carrier amplitude W_k:

    base_k  = inc0 * D_k
    inc_mod = base_k * ratio
    inc_car = base_k + I * 32768 * sin(phase_mod_k)        (no DC blocker)
    y = (4/3) * G * sum over k of carrier_out_k

with I = Tl + e * TEl. Voice tunings, as Q14 factors (voice 2 is computed from voice 1's already rounded increment):

| Wave | D_0 | voice 1 factor | voice 2 factor (applied to voice 1) | resulting D_1, D_2 | modulator ratio | random depth |
|---|---|---|---|---|---|---|
| F2 | 1 | 16527/16384 | 16103/16384 | 1.00873 (+15.0 cents), 0.99143 (-14.9 cents) | rho | 0 |
| F3 | 1 | 23527/16384 | 6103/16384 | 1.43597 (+626 cents), 0.53490 (-1083 cents) | rho | 0.25 |
| F4 | 1 | (8384 + 160 * S)/16384 | (32384 - 320 * S)/16384 | S = 0: 0.5117, 1.0114; S = 50: 1, 1; S = 99: 1.4785, 0.0635 | 1.0 (fixed) | 0.25 |
| C3 | as F3 | | | | rho | 0.25 |

S is the Spectra raw value. The F4 factors are given in the research notes. The F2 and F3 Q14 integers are derived here: they are the only Q14 values that reproduce the published ratios to all five digits under the same "voice 2 from voice 1" rule.

**Voice weights.** Voice 2 always has w = 0.5. Voices 0 and 1 get

    w_k = 0.5 + U_k * depth * (1 - 2^-n) / 2

with U_k from the channel's generator (tone-common 11, one draw for voice 0 and one for voice 1), depth from the table and n the block-exponent count at the hit. Right after another hit (n = 0) the weights are 0.5; a hit into a decayed voice varies them by up to +-0.125. The weight changes the level and the punch ceiling Mmax, not the pitch.

A full-velocity hit without punch peaks at (4/3) * 3 * (0.5/2)/4 = 0.25 of full scale.

## 5. Retrigger

Only the carrier phases are touched: each carrier merges the new target T into its ringing sine (tone-common 8, divisor 4, cap Mmax). Modulator phases, the DC blocker state and the timbre envelope continue; the timbre envelope takes the soft re-hit rule (e + v/4 when v < e).

## 6. Bend limit

F1 to F6 never limit an upward bend apart from the increment clamp at 32767 (decision 10). C3 caps positive B at Limit(i) * 1024 / 32768, where Limit is a per-pitch-index table (gap G-F5). Syd Drums keeps this C3 behaviour.

## 7. Test expectations

- F1, Timbre 0, Timb Env 0: I = 0, the output is a pure interpolated sine at inc0 (Pitch 120: 261.52 Hz), peak 0.25 * G at v = 1.0 and 0.248 at MIDI velocity 127.
- F1, Spectra 50: operator 2 at inc0 (1:1); Spectra 62: 2 * inc0; Spectra 0: inc0 * 57/1024.
- F5: operator 2 at inc0 * 2047/1024 whatever Spectra is.
- F4, Spectra 50: three voices in unison, sounding like one voice at three times the voice level.
- F2, Pitch 120: voice increments 450, 453.9 and 450.0 * 0.99143 = 446.1 (before rounding).
- F2: the voice weights never vary (depth 0), whatever the generator returns.
- C3, pitch index 0: 329.63 Hz (increment 567.2 before rounding); index 64: 659.26 Hz.
- Timb Dec 25, any FM wave: the index envelope falls 60 dB in about 0.42 s.

## 8. Exactness gaps

- **G-F1** Increment arithmetic: rounding of r * inc0 (and whether 1.5 * rho for F6 is rounded once or from the rounded rho), of the Q15 index-times-sine products, and how a total increment outside 0..65535 wraps.
- **G-F2** Whether the F1 to F6 base increment table is exactly the first formula of tone-common 3.2 (the research notes call the FM pitch "exact" against 440 * 2^((n - 69)/12) Hz) and the rounding of the C3 curve.
- **G-F3** Saturation of the index Tl + e * TEl at 1.0.
- **G-F4** DC blocker: exact Q15 coefficients (derived here from five-digit decimals) and its state precision.
- **G-F5** C3 bend limit table: not in the research notes.
- **G-F6** Carrier amplitude arithmetic: the /4 scaling, the punch share division, the block exponent (tone-common G-C11), and the 4/3 output factor in fixed point.
- **G-F7** Voice weights: rounding of the weight formula, and which hit counts as "normal" (the notes say weights are 0.5 "at a normal hit" and vary "on a re-hit while still decaying"; with the (1 - 2^-n) factor a hit right after another gets no variation and a hit after a long decay gets the most, which is how this spec reads it).
