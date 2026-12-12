# Tone models: common behaviour

Functional spec for the tone section of a Syd Drums channel. This file covers what all tone models share. The models themselves are in:

- [tone-analog.md](tone-analog.md): A1 to A6
- [tone-tbridge-ring.md](tone-tbridge-ring.md): t1, r1, r2
- [tone-fm.md](tone-fm.md): F1 to F6 and C3
- [tone-cymbal.md](tone-cymbal.md): C1, C2
- [tone-partials.md](tone-partials.md): H1 to H7, P1 to P4, d1 to d9 and the two extra waves d10, d11

The target is a sample-by-sample match with the reference emulator (decision 3). Where this spec cannot yet give the exact integer arithmetic, the point is listed under "Exactness gaps" at the end of the file concerned. Those gaps must be closed (by the research side delivering a formula, a fit with its error, or a test vector) before the module can pass a bit-exact comparison.

## 1. Conventions

**Sample rate.** Fs = 78,000,000 / 2048 = 38,085.9375 Hz. Every tone model runs at this rate in integer arithmetic. Resampling to the host rate happens after the channel sum.

**Fixed point.** "Q15 value x" means x / 32768; 1.0 is written for 32767 where a Q15 word must hold it. The original engine works with 16-bit words, 40-bit saturating accumulators and convergent rounding (round half to even) where a result is rounded. Word formats and the meaning of a fractional product follow [README.md](README.md) (a Q15 x Q15 product is held as a Q31 value in an accumulator). "Rounded to Q15" means taking the upper 16 bits with convergent rounding unless a section says otherwise.

**Phase.** Every oscillator is a 16-bit unsigned phase accumulator that wraps modulo 65536 (65536 = one cycle). The per-sample increment `inc` is an integer in 0..32767, so f = inc * Fs / 65536 (steps of 0.5811 Hz, maximum just under Fs/2). Some models describe the phase as a signed ramp phi = 2 * (phase / 65536) - 1 in [-1, 1); this is the same 16-bit word read as a signed number with the top bit flipped.

**Output scale.** Each model delivers one signed value per sample, the tone signal y, where 1.0 is the full scale of the channel's 32-bit word (Q31). The channel tail ([effects-and-output.md](effects-and-output.md)) adds the noise signal and divides by 4, then applies distortion, click, EQ, level and pan. The analog-family notes state their gains at the tail input without naming the word; this spec assumes the same Q31 scale for all families (gap G-C17). A full-velocity hit without punch reaches about 0.25 (FM models) to 0.5 (single-sine models) of this scale.

**Velocity.** v is the trigger velocity as a Q15 fraction. From MIDI, v = velocity * 256 / 32768 = velocity / 128 (127 gives 0.9922); the channel's velocity curve ([voice.md](voice.md)) is applied first.

**Tone parameters** (raw values as stored in a program):

| Parameter | Raw range | Default | Shown as |
|---|---|---|---|
| Wave | code 0..39 (table in section 2) | code 7 (d1) | name |
| Spectra | 0..99 | 50 | 0..99 |
| Timbre | 0..50 | 0 | 0..50 |
| Timb Env | 0..50 | 25 | 0..50 |
| Timb Dec | 0..50 | 25 | 0..50 |
| Punch | 0..5 | 0 | OFF, L1, L2, L3, PUP, Pdn |
| Decay type | 0..1 | 0 | E, L |
| Decay | 0..50 | 25 | 0..50 |
| Dec Lo | 0..51 | 0 | OFF (0), then 0..50 (raw 1..51) |
| Pitch | 0..255 | 120 | raw/2 as a MIDI note, 0.0..127.5 (120 = 60.0) |
| Bend | 0..100 | 50 | raw - 50, -50..+50 (50 = no bend) |
| Bend Time | 0..50 | 25 | 0..50 |
| Mix (channel) | 0..40 | 20 | noise only (0) to tone only (40) |

**Update rates.** Rates are fixed fractions of Fs and are part of the sound (the bend, for example, is a 32-sample staircase).

| Rate | Interval | What runs at it |
|---|---|---|
| Fs | 1 sample | oscillators, filters, output |
| Fs/2 | 2 samples | amplitude and timbre envelopes of A1 to A6, t1, F1 to F6, C3, H1 |
| Fs/4 | 4 samples | amplitude envelopes of r1/r2, C1/C2 and the 16-partial bank; C1/C2 filter coefficient |
| Fs/16 | 16 samples | oscillator helpers: A2 to A5 mix smoother, t1 pitch-drop period |
| Fs/32 | 32 samples | pitch: base increment, bend envelope, pitch punch, all phase increments |
| Fs/256 | 256 samples | block-exponent renormalisation of the envelopes (section 5.7) |

The phase of each periodic update relative to the hit is an exactness detail (gap G-C1).

## 2. Waves

The stored code is what a program file holds. The interface shows the waves in the order below; the two extra waves (decision 10) come after the 38 originals.

| UI # | Name | Full name | Code | Family (file) |
|---|---|---|---|---|
| 1 | A1 | Sine | 23 | analog |
| 2 | A2 | Triangle | 26 | analog |
| 3 | A3 | Saw | 24 | analog |
| 4 | A4 | Square | 25 | analog |
| 5 | A5 | HP square | 36 | analog |
| 6 | A6 | Pulse | 37 | analog |
| 7 | r1 | Ring 1 | 38 | t-bridge/ring |
| 8 | r2 | Ring 2 | 39 | t-bridge/ring |
| 9 | t1 | T-bridge | 35 | t-bridge/ring |
| 10..15 | F1..F6 | FM 1..6 | 28..33 | FM |
| 16..22 | H1..H7 | Harmonic 1..7 | 0..6 | partials |
| 23..26 | P1..P4 | Tuned perc 1..4 | 15..18 | partials |
| 27..34 | d1..d8 | Drum head 1..8 | 7..14 | partials |
| 35 | d9 | Drum head 9 | 27 | partials |
| 36 | C1 | Cymbal 1 | 21 | cymbal |
| 37 | C2 | Cymbal 2 | 22 | cymbal |
| 38 | C3 | Cymbal 3 (FM) | 34 | FM |
| 39 | d10 | Drum head 10 (extra) | 19 | partials |
| 40 | d11 | Drum head 11 (extra) | 20 | partials |

The naming of the extra waves is discussed in tone-partials.md section 8.

## 3. Pitch

### 3.1 Pitch index

i = clamp(Pitch + o, 0, 255), with o = 2 * (note - 60) when the channel is in chromatic mode (decision 4; the played MIDI note sets the pitch, Pitch 120 = keyboard tracking) and o = 0 otherwise. One index step is half a semitone for all waves except C1/C2 (linear) and C3 (64 steps per octave).

Note: the pitch-dependent timbre filter key of the analog family (tone-analog.md) uses the Pitch parameter, not this index.

### 3.2 Base increment b(i)

| Waves | Base increment |
|---|---|
| A1 to A6, t1, r1, r2, F1 to F6, all partial waves | b = round(65536 * 440 * 2^((i/2 - 69)/12) / Fs) |
| C1, C2 | b = 224 + 800 * i / 255 (linear in frequency: 130.2 Hz + 1.82 Hz per step) |
| C3 | b from f = 329.63 * 2^(i/64) Hz, b = round(65536 * f / Fs) |

Reference values of the first formula: i = 0 gives 14 (8.14 Hz), i = 120 gives 450 (261.52 Hz), i = 138 gives 757 (439.93 Hz), i = 255 gives 22217 (12,911 Hz). The rounding of the C1/C2 and C3 formulas is gap G-C2.

The interface shows the pitch as the note name of Pitch/2 plus the frequency of b (for C1/C2 and C3 the note name is not meaningful; show Hz only).

### 3.3 Phase increment of the fundamental

Every 32 samples the fundamental increment is recomputed:

    inc0 = clamp( b * (1 + B * e_b) * (1 + P_p * v^4 * punch_active), 0, 32767 )

where B is the bend depth (3.4), e_b the bend envelope (3.5) and the last factor the pitch punch (3.6). Each family derives its other oscillators from inc0 and b in its own way (see the family files). The clamp to 32767 is the only upper limit for F1 to F6 and the partial waves: up-bends are never limited further (decision 10). C1/C2 scale positive bends down and C3 limits them (see their files).

The intermediate rounding of this product chain is gap G-C3.

### 3.4 Bend depth B(Bend)

B is a signed factor set by the Bend parameter. At a full-velocity hit the start pitch ratio is 1 + B. The original stores B as a small floating-point pair (16-bit mantissa, power-of-two exponent). A fitted formula, with u = (raw - 50) / 50:

    1 + B = 2^( 9 * u^1.55)      for u >= 0  (up to 9 octaves)
    1 + B = 2^(-4 * |u|^1.55)    for u <  0  (down to 4 octaves)

Check values (raw: B): 0: -0.9375 (exact: -15/16), 25: -0.612, 30: -0.488, 40: -0.205, 45: -0.075, 50: 0, 55: +0.19, 60: +0.672, 70: +3.51, 75: +7.4, 80: +15.9, 90: +81.5, 100: +511 (exact). The fit matches all of these within 0.25 % of the ratio 1 + B. It is not the exact table (gap G-C4).

### 3.5 Bend envelope e_b

- At a hit: e_b = v if v >= e_b, else e_b is left unchanged (a softer hit during a strong bend keeps the larger value).
- Every 32 samples: e_b = e_b * (1 - k / 65536), k = BendCoef(Bend Time).
- The original treats a fully decayed e_b as a special case (gap G-C5).

BendCoef is a table of 51 integers. Its time constant tau = -32 / (Fs * ln(1 - k/65536)):

| Bend Time | 0 | 10 | 15 | 20 | 25 | 30 | 40 | 50 |
|---|---|---|---|---|---|---|---|---|
| tau | 1.6 ms | 10 ms | 20 ms | 33 ms | 50 ms | 71 ms | 150 ms | 2.9 s |
| k (approx.) | 26770 | 5280 | 2700 | 1650 | 1090 | 770 | 360 | 19 |

The k row is computed back from the times; the exact table is gap G-C6. Note the steep rise between 40 and 50.

### 3.6 Pitch punch (Punch = PUP or Pdn)

For the first period of the fundamental after a hit, inc0 is multiplied by (1 + P_p * v^4) with P_p = +1 (PUP, up to an octave up) or -0.5 (Pdn, up to an octave down). L1 to L3 and OFF give P_p = 0.

Duration: a counter starts at 2048 on the hit. Every 32-sample pitch update subtracts inc0 from it; the punch factor applies while the counter is above zero. Since 2048 * 32 = 65536, this lasts one period of the fundamental, rounded to whole 32-sample blocks. Whether the subtracted inc0 is the punched or the unpunched value is gap G-C7 (the manual's description, "first cycle one octave up", fits the punched value).

## 4. Velocity terms

| Term | Used for |
|---|---|
| v | amplitude target, bend envelope start, timbre envelope start |
| v/2 | strike amplitude of sine-based models |
| v^2 | punch (L1 to L3) amplitude |
| v^4 | pitch punch (PUP, Pdn) |
| v/4 | soft re-hit increment of the analog and cymbal envelopes and of the timbre envelopes |
| ((v - 0.25)/0.75)^2 | Dec Lo crossfade (5.5) |

The powers are formed with Q15 multiplications (rounding: gap G-C3).

## 5. Amplitude envelope

Every model's amplitude has two parts: a **punch part** P (Punch L1 to L3) that falls linearly and fast, and a **body part** D that follows the Decay setting.

### 5.1 Punch levels

| Punch | OFF | L1 | L2 | L3 | PUP | Pdn |
|---|---|---|---|---|---|---|
| Pamt (Q15) | 0 | 6759 (0.2063) | 16384 (0.5) | 32767 (1.0) | 0 | 0 |

How Pamt enters the hit level differs per family (analog: P0 = D0 * Pamt with output 2P + D; sine models: punch share Pamt * v^2 of the strike; FM: p * v^2). C1/C2 ignore L1 to L3.

### 5.2 Punch decay

The punch part falls linearly from its start value P(0) to zero. Per Fs/2 tick it drops by P(0) * PunchRate(Decay) / 2^32 (per Fs/4 tick, by P(0) * PunchRate / 2^31 for models that update at Fs/4, which gives the same time). Time to zero:

| Decay | 0 | 10 | 20 | 25 | 30 | 40 | 50 |
|---|---|---|---|---|---|---|---|
| punch time | 2 ms | 12 ms | 29 ms | 42 ms | 59 ms | 110 ms | 200 ms |

PunchRate is a 32-bit value per Decay step, PunchRate = 2^32 / (T * Fs/2) for punch time T. Only these anchor times are known (gap G-C8). r1/r2 run this at Fs/4 with the Fs/2 step size, so their punch lasts twice as long.

### 5.3 Body decay, type E (exponential)

Per update, D = D * (1 - c / 65536). The coefficient c comes from two curves:

- **DecayParam(d)**, d = 0..50: an integer proportional to the decay time. Approximate values (derived from the published decay times): d = 0: 8, 10: 291, 20: 1147, 25: 2048, 30: 3605, 40: 10980, 50: 32767. Above d = 20 it grows by about a factor 3 per 10 steps.
- **ExpCoef(j)**: the per-update coefficient for a time index j, about 1790 / j, never below 2, with linear interpolation between integer j.

For models that update at Fs/2, c = ExpCoef(x / 32); for models that update at Fs/4, c = ExpCoef(x / 64), where x is the velocity-weighted decay parameter of 5.5. Both give the same decay times. The time constant is about 1.92 ms * x / 32.

T60 of the body at full velocity:

| Decay | 0 | 10 | 20 | 25 | 30 | 35 | 40 | 45 | 47..50 |
|---|---|---|---|---|---|---|---|---|---|
| T60 | 7.6 ms (Fs/2 models), 14 ms (Fs/4 models) | 0.12 s | 0.47 s | 0.85 s | 1.49 s | 2.64 s | 4.75 s | 7.9 s | 11.9 s |

From Decay 47 up c sits at its minimum of 2, so the longest decays are the same and long decays come in coarse steps. Exponential decays never reach zero by themselves. Both tables are gap G-C9.

### 5.4 Body decay, type L (linear)

D falls linearly from its start value g to zero and stops there. Per Fs/4 update it drops by g * R / 2^31 (per Fs/2 update by g * R / 2^32), with R = LinRate(x), about 9.24e8 / x. The time to zero does not depend on the start level:

| Decay | 0 | 10 | 20 | 25 | 30 | 40 | 50 |
|---|---|---|---|---|---|---|---|
| time to zero | 2 ms | 71 ms | 0.28 s | 0.50 s | 0.88 s | 2.68 s | 8.0 s |

LinRate is gap G-C9 too.

### 5.5 Dec Lo crossfade

Dec Lo gives a second decay setting for soft hits. The weights are fixed at the hit:

- Dec Lo OFF (raw 0): w_hi = 1, w_lo = 0.
- Dec Lo on (raw 1..51, decay value dl = raw - 1): w_hi = (max(0, v - 0.25) / 0.75)^2, w_lo = 1 - w_hi.

The decay quantities are mixed with these weights before use: for E, x = w_hi * DecayParam(Decay) + w_lo * DecayParam(dl); for L, R = w_hi * LinRate(Decay) + w_lo * LinRate(dl). Hits below a quarter of full velocity use the Dec Lo setting only. The punch decay always uses Decay. The same rule applies to every family; per-partial variants are in tone-partials.md.

### 5.6 Who updates where

| Family | Envelope rate | Notes |
|---|---|---|
| A1 to A6, t1, F1 to F6, C3 | Fs/2 | |
| H1 | Fs/2 | |
| other partial waves | Fs/4 | |
| C1, C2 | Fs/4 | |
| r1, r2 | Fs/4 | uses the Fs/2 step sizes, so all r1/r2 envelope times double (stated for the punch and timbre envelope; assumed for the body, gap G-C10) |

### 5.7 Block exponent

The original keeps each channel's amplitudes as 16-bit words that share one block exponent. Every 256 samples, if all amplitude parts of the channel are below 0.5, all of them are doubled and the exponent counter goes up by one, at most 16 times. A hit resets the counter to 0. The counter n is also the "how far has the previous sound decayed" measure used by the per-hit random variation (section 11): n steps mean about n * 6 dB.

A floating-point version can ignore the block exponent. A bit-exact version must keep it, including which values are doubled and the precision lost at each step (gap G-C11).

## 6. Timbre envelope

Models that use Timb Env and Timb Dec drive them from a timbre envelope e(t):

- At a hit: e = v; if the new v is smaller than the current e, e = e + v/4 instead (saturating at 1.0).
- Decay: exponential, with the same ExpCoef and DecayParam curves as the amplitude, taking the Timb Dec value as the decay setting at twice the speed: per Fs/2 tick, e = e * (1 - ExpCoef(k/2) / 65536), with k = round(DecayParam(Timb Dec) / 32).
- T60 of e: Timb Dec 0: 7 ms, 10: 53 ms, 25: 0.42 s, 50: 5.9 s.

Variants: the analog family adds a 1 ms linear rise (A3 excepted, see tone-analog.md), C1/C2 decay four times slower, r1/r2 twice as slow, and the partial bank and t1 use Timb Env and Timb Dec at the hit only, without a running envelope.

## 7. lin() and the Q15 squares

Several models map a 0..50 control to a fraction: lin(x) = x * 655 / 32768 for x < 50 and lin(50) = 1.0 (32767). lin2(x) = lin(x)^2 as a Q15 product. The partial bank uses a slightly different scale for Timbre (floor(655.36 * x), see tone-partials.md). Which scale each model uses is stated in its file; the rounding of the squares is gap G-C3.

## 8. Retrigger: hits while the channel still sounds

Nothing in the tone section is reset on a hit. In particular:

- Oscillator phases continue. Only the A6 and A2/A3 rules in tone-analog.md move a phase, and the sine models adjust the phase as part of the merge below.
- Envelopes continue from their current level and get the new hit added according to the family's rule (analog and cymbal: D = v, or D + v/4 when v is smaller than the remaining D, saturating at 1.0).
- The Dec Lo weights, the decay rates and the linear-decay start values are recomputed from the new hit.

**Sine merge.** Sine-based voices (A1, t1, r1/r2, the FM carriers, every partial) treat a hit as adding a new sine of amplitude N at phase 0 to the ringing sine of amplitude O and phase angle theta (in (-pi, pi]). The result is one sine with:

    A_new = min( |N - O| + 2 * min(N, O) * |cos(theta / m)|, cap )
    phi_new = asin( O * sin(theta) / A_new ), taken on the far branch (pi - phi_new) when |theta| >= pi/2 and O > 260/32768

This is an approximation of the magnitude and angle of the phasor sum N + O*e^(i*theta): exact for theta = 0 (N + O), theta = pi (|N - O|) and N = O. A hit into silence gives A_new = N, phi_new = 0. The cap and the divisor m depend on the model:

| Where | m | cap |
|---|---|---|
| partials 0 and 1 of the partial bank, FM carriers | 4 | partial bank: S_0 + 2P for partial 0, 1.0 for partial 1; FM: (w + 2p)/4 |
| partials 2 and up of the partial bank | 2 | 1.0 |
| A1, t1, r1/r2 partial 0 | 2 | 1 + 2 * Pamt |
| r1/r2 partials 1 to 9 | 1 | 1.0 |

The research notes describe the same operation with different divisors in different places; this is likely a difference in how theta was measured, not in the arithmetic (gap G-C12). The new amplitude becomes the new start value of the decay (so a linear decay restarts from it), and the punch share is recomputed from the new strike. The arcsine, cosine and the division are done with tables and integer division in the original (gap G-C12).

## 9. Mix tone gain

The Mix parameter belongs to [effects-and-output.md](effects-and-output.md) section 1, which defines the tone gain G; the tone model applies it:

    G = (Mix / 20)^2 for Mix <= 20, G = 1.0 for Mix > 20

Each model multiplies its output by G as its last step (the formulas in the family files show where). G is not smoothed. Its Q15 form and the moment a changed Mix reaches the tone model are owned by effects-and-output.md (gap G-C13).

## 10. Mute group choke and live edits

**Choke.** When a mute-group hit chokes a channel ([voice.md](voice.md) section 7), its tone envelope is released fast. The tone research notes do not describe this release (rate, shape, whether the punch part and the timbre envelope are cut too). Proposal until the research side confirms: the same fast release as the noise envelope (about 5.4 ms from full level, [envelopes.md](envelopes.md) section 7) applied to every amplitude part of the tone model (gap G-C15).

**Live edits.** The tone notes say which values are fixed at the hit: the strike amplitudes, the open count K, the Dec Lo weights and the decay coefficients (recomputed only at a hit), and the t1 crossfade. Values recomputed on their periodic update from the current parameter values: the phase increments (Pitch, Bend, Spectra, every 32 samples), the analog and cymbal lowpass coefficients (Timbre, Timb Env) and the FM index. For the others the original's behaviour is not stated (gap G-C16). In normal mode Syd Drums latches hit-shaping parameters at note start (README, reference mode item 5).

## 11. Per-hit random variation

The partial bank, r1/r2, F3, F4 and C3 vary their partial or voice levels a little on every hit. The original draws the values from one linear congruential generator shared by all channels and other code, so the exact sequence depends on the whole history of the instrument. Syd Drums keeps the effect but uses its own generator (decision 10); only the statistics need to match.

**Generator.** One xorshift32 state per channel:

    x ^= x << 13;  x ^= x >> 17;  x ^= x << 5;      (32-bit unsigned)
    r = (int16)(x >> 16)                              (signed, -32768..32767)
    U = r / 32768                                     (uniform in [-1, 1))

The state is seeded at engine reset with a fixed non-zero value per channel (for example 0x12345678 + channel number * 0x9E3779B9, never 0), so offline renders repeat exactly. Every hit draws exactly the number of values the model specifies (one per varied partial or voice, in partial order), even when the depth is zero, so the draw count does not depend on the history.

**Required statistics.** U is uniform over 65536 equally spaced values in [-1, 1), independent between draws. The depth that scales U depends on n, the block-exponent count of section 5.7 at the moment of the hit (n * 6 dB = how far the previous sound had decayed): depth factor (1 - 2^-n). A hit right after another (n = 0) gets no variation; a hit into a decayed channel gets the full depth (the partial bank's formula has an unresolved quirk at n = 16, tone-partials.md gap G-P6). The per-model formulas are in the family files.

**Testing.** The generator sits behind an interface so the test harness can feed the values the reference emulator drew. Then a random-variation hit can be compared bit for bit too.

## 12. Interface labels and unused controls

The label above the Spectra and Timbre knobs follows the selected wave (decision 15). Unused controls are greyed out. Bend, Bend Time, Pitch, Decay, Decay type and Dec Lo work on every wave.

| Waves | Spectra label | Timbre label | Timb Env label | Timb Dec label | Unused |
|---|---|---|---|---|---|
| A1 | - | - | - | - | Spectra, Timbre, Timb Env, Timb Dec |
| A2, A3, A4, A5 | Detune | Filter | Filter env | Filter decay | none |
| A6 | Pulse width | Filter | Filter env | Filter decay | none |
| t1 | Osc 2 pitch | Osc mix | Mix velocity | Osc 2 decay | none |
| r1, r2 | Mod pitch | Filter | Filter env | Filter decay | none |
| F1, F5, F6 | FM ratio | FM amount | FM env | FM decay | none |
| F2, F3, C3 | FM ratio | FM amount | FM env | FM decay | none |
| F4 | Spread | FM amount | FM env | FM decay | none |
| C1, C2 | Resonance | Filter | Filter env | Filter decay | Punch L1 to L3 have no effect |
| H1 | Partial pitch | Partials | Brightness | Upper decay | none |
| H2 to H7 | Stretch | Partials | Brightness | Upper decay | none |
| P1 to P4, d1 to d11 | Overtone tune | Partials | Brightness | Upper decay | none |

## 13. Shared sine source

All sine oscillators read one 2048-entry table of one sine cycle, s[n] for n = 0..2047, in Q15. The 16-bit phase splits into an 11-bit index (phase >> 5) and a 5-bit fraction (phase & 31). Two read modes:

- **Interpolated**: s[idx] + ((s[idx+1] - s[idx]) * frac) / 32, with idx + 1 wrapping to 0.
- **Truncated**: s[idx].

The output for a sample uses the phase before that sample's increment is added. Which oscillators interpolate is stated per model.

Proposed table: s[n] = round(32767 * sin(2 * pi * n / 2048)). The original builds its table at power-on; whether its values, its phase convention and the interpolation rounding are exactly these is gap G-C14 (the partial-bank notes mention a "table phase convention" without describing it). This is the first thing to check against the reference, because every sine model depends on it.

## 14. Exactness gaps (common)

- **G-C1** Phase of the periodic updates relative to the hit. [README.md](README.md) "Frame grid" fixes the channel frame counter and puts the tone pitch refresh, pitch punch and bend decay at n = 16 (mod 32), renormalisation at n = 128 (mod 256) and note starts at n = 8 (mod 16). Which group runs the tone envelope ticks (Fs/2, Fs/4), the Fs/16 helpers and the timbre filter update, and in which order inside a group, is not in the tone notes.
- **G-C2** Rounding of the C1/C2 linear pitch formula and of the C3 exponential pitch formula (only the formulas are known). The first formula of 3.2 is stated as exact (to within 0.5, so ties need checking).
- **G-C3** Intermediate rounding of all multiplication chains: inc0 (bend times punch), v^2, v^4, lin2, the Dec Lo weights.
- **G-C4** BendDepth table: the 1.55-power fit matches the 13 published points within 0.25 %; maximum error over all 101 values, and the mantissa/exponent quantisation and how B * e_b * b is multiplied out, are not known.
- **G-C5** The bend envelope's special case for a fully decayed e_b at a hit (referred to, not described, in the research notes).
- **G-C6** BendCoef table: only eight anchor times; values between 40 and 50 unknown.
- **G-C7** Pitch punch counter: punched or unpunched inc0 subtracted; whether the counter test is "> 0" or ">= 0".
- **G-C8** PunchRate table: seven anchor times only.
- **G-C9** DecayParam, ExpCoef and LinRate tables: anchor values and approximate shapes only (ExpCoef about 1790/j with up to 24 % deviation at small j). These three tables set every decay in the instrument; they need generator formulas with exact rounding or fits with stated error.
- **G-C10** r1/r2 body decay times: whether the Fs/4 update doubles them like the punch and timbre envelope.
- **G-C11** Block exponent: the exact doubling test, which values take part, how the low bits are handled.
- **G-C12** Sine merge: the angle divisor m per use (the notes disagree), the arcsine/cosine resolution, the division rounding and the exact branch test.
- **G-C13** Mix tone gain: Q15 form and update timing (channel spec).
- **G-C14** The shared sine table (section 13).
- **G-C15** Fast release of the tone envelope on a mute-group choke: not in the tone research notes.
- **G-C16** Which tone parameters the original reads continuously and which only at a hit, beyond those listed in section 10.
- **G-C17** Output scale of the analog family relative to the Q31 channel word (the analog notes give gains "at the channel-tail input" without naming the scale; the partial-bank and FM notes use the Q31 word).
