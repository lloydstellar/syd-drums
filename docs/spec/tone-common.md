# Tone models: common behaviour

Functional spec for the tone section of a Syd Drums channel. This file covers what all tone models share. The models themselves are in:

- [tone-analog.md](tone-analog.md): A1 to A6
- [tone-tbridge-ring.md](tone-tbridge-ring.md): t1, r1, r2
- [tone-fm.md](tone-fm.md): F1 to F6 and C3
- [tone-cymbal.md](tone-cymbal.md): C1, C2
- [tone-partials.md](tone-partials.md): H1 to H7, P1 to P4, d1 to d9 and the two extra waves d10, d11

The target is a sample-by-sample match with the reference emulator (decision 3). Each family file gives a readable description first and then an "Integer form" section with the exact arithmetic. The few places that are not exact yet are listed under "Remaining gaps" at the end of each file.

## 1. Conventions

**Sample rate.** Fs = 78,000,000 / 2048 = 38,085.9375 Hz. Every tone model runs at this rate in integer arithmetic. Resampling to the host rate happens after the channel sum.

**Phase.** Every oscillator is a 16-bit unsigned phase accumulator that wraps modulo 65536 (65536 = one cycle). The per-sample increment `inc` is an integer in 0..32767, so f = inc * Fs / 65536 (steps of 0.5811 Hz, maximum just under Fs/2). Sine oscillators read their waveform at the phase before that sample's increment is added; the saw, triangle and pulse oscillators of A2 to A6 and the C1/C2 squares add the increment first and read the new phase. Some models read the phase as a signed ramp phi = 2 * (phase / 65536) - 1 in [-1, 1); this is the same 16-bit word read as a signed number with the top bit flipped.

**Output scale.** Every model, of every family, delivers one 40-bit accumulator value per sample on the scale of [README.md](README.md): value A / 2^31, so 1.0 is 2^31. The Mix tone gain is already applied. The channel tail ([effects-and-output.md](effects-and-output.md)) adds the noise signal to this accumulator and divides by 4. A full-velocity hit without punch reaches about 0.25 (FM models) to 0.5 (single-sine models) of this scale.

**Velocity.** v is the trigger velocity as a Q15 word. From MIDI, v = velocity * 256 (127 gives 32512 = 0.9922); the channel's velocity curve ([voice.md](voice.md)) is applied first.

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

**Update rates.** Rates are fixed fractions of Fs and are part of the sound (the bend, for example, is a 32-sample staircase). The frame-counter phase of each group is fixed in section 14.

| Rate | Interval | What runs at it |
|---|---|---|
| Fs | 1 sample | oscillators, filters, output |
| Fs/2 | 2 samples | amplitude and timbre envelopes of A1 to A6, t1, F1 to F6, C3, H1; timbre lowpass coefficient of A2 to A6 |
| Fs/4 | 4 samples | amplitude envelopes of r1/r2, C1/C2 and the 16-partial bank; timbre envelope and filter coefficient of r1/r2 and C1/C2; A5 highpass coefficients |
| Fs/16 | 16 samples | oscillator helpers: edge-correction reciprocals of A2 to A6, A2 to A5 mix smoother, t1 period and pitch-drop coefficient |
| Fs/32 | 32 samples | pitch: bend envelope decay, pitch punch, all phase increments |
| Fs/256 | 256 samples | bend envelope renormalisation, block-exponent renormalisation of the amplitudes (section 5.7) |

### 1.1 Integer notation used in the tone files

All words are 16 bits. "Signed" and "unsigned" say how a word is read.

| Notation | Meaning |
|---|---|
| ACC, A | 40-bit signed accumulator, value A / 2^31. Every addition into an ACC saturates at -2^39 and 2^39 - 1 |
| `a·b` | fractional product of two signed words into an ACC: the integer 2ab |
| `W(x)` | the word x placed in the upper half of an ACC: x * 2^16 |
| `A >> s` | arithmetic shift right by s, saturating; a negative s shifts left. Shifts by a block exponent or a stored shift word use the signed value clamped to -16..16 |
| `rs(A)` | sat16 of A / 2^16 rounded half to even (README `sat16(rnd(A))`). `rs(A, s)` = rs(A >> s) |
| `ts(A)` | sat16 of floor(A / 2^16) (store without rounding) |
| `qmul(a, b)` | rs(a·b), as in README |
| `lo(A)` | A mod 65536 |
| `x ⊕ y`, `x ⊖ y` | 16-bit add and subtract with wrap-around, no saturation |
| `|x|'` | one's-complement magnitude: x for x >= 0, -x - 1 for x < 0 |
| `x >>> n` | logical right shift of the unsigned word x by n; n = 16 gives 0 |
| `(hi:lo)` | a 32-bit value; hi is the audible part of an envelope word, lo its fraction |
| `mul32x16(R, g)` | 32-bit value R times a word g (g >= 0 wherever it is used): A = floor(2 * lo(R) * g / 2^16) + 2 * hi(R) * g, hi read signed |
| `store32(A)` | the 32-bit value (ts(A) : lo(A)) |
| `divf(a, b)` | fractional division, used with a >= 0: b = 0 is replaced by 1; q = floor(32768 * a / b); if q > 32767 the result is 32767 |

**Pseudo-float.** A pair (e, m) of signed words with value m / 32768 * 2^-e. nsb(m) is the number of redundant sign bits of m (bits 14 down to 0 equal to bit 15, counted from the top, 0..15).

- `pf_mul((ea, ma), (eb, mb))` = (ea + eb + nsb(ma) + nsb(mb), rs((ma·mb) >> -(nsb(ma) + nsb(mb)))): both mantissas are normalised before the product, so the result keeps 15 bits.
- `pf_apply((e, m), x)` = rs((m·x) >> clamp(e, -16, 16)): the word x scaled by the pseudo-float.

**Interpolated table read.** For a table T and a 16-bit index word x: `T<x>` = T[i] + floor((T[i+1] - T[i]) * f / 32) with i = x >> 5 and f = x & 31 (the difference is signed, the floor rounds towards minus infinity). The sine table (section 13) and the exponential coefficient table K ([envelopes.md](envelopes.md) section 2) are read this way.

**Envelope steps.** Amplitudes are 32-bit values (hi:lo).

- Linear step by a 32-bit decrement R: (hi:lo) = (hi:lo) - R with 32-bit wrap; then, if hi is negative, hi = 0 (lo keeps its wrapped value).
- Exponential step by a coefficient c: (hi:lo) = (hi:lo) - hi * c, where hi * c is the unsigned 32-bit product. With c / 65536 this is A = A * (1 - c / 65536) apart from the truncation in lo.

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

### 2.1 Wave change

The original does not switch the model the moment Wave changes. A Wave write does two things at once: the model that is playing gets the same fast release as a mute-group choke (its kill routine, section 10), and a countdown of 5 starts for the channel. The new wave is stored as pending; until the switch the old wave stays selected for everything else, so the old model keeps running and every other parameter edit acts on it as usual.

**Wave clock.** The countdown is stepped by a timer of the original's main loop that runs on the 749.94 Hz time base of the echo (echo.md 7): it fires on every fourth tick of that clock (period 4 x 13001/256 = 203.14 frames, 5.33 ms). Each firing steps the countdown of every channel that has one; at 0 the switch happens. Because the write can come anywhere in a period, the switch follows it after 4 to 5 periods: 813 to 1016 frames, 21 to 27 ms. On the hardware the main loop adds a few frames of jitter. In reference mode the clock fires on the first time-base tick whose count c satisfies c - due > 0 (16-bit), with due starting at 3, and then every fourth tick (due = c + 3 each time), so the test fixes its phase together with the echo clocks.

**What the fade does.** The kill only sets the old model's decrements to the choke values (section 10), so the old sound falls by 1/64 per envelope tick (E) or 128 per tick (L). At the switch it is gone from the output at once, without a further ramp. How far it has faded by then depends on the family: an exponential body on an Fs/2 model is 55 to 70 dB down, on an Fs/4 model (partial bank, r1/r2, C1/C2) only 28 to 35 dB. Things that rebuild the decrements during the countdown undo the fade, exactly as they undo a choke: a hit (it strikes the old model at full level, and that sound is then cut at the switch) and the handlers of Decay, Dec Lo, Timbre and Timb Dec (section 10). A second Wave write during the countdown replaces the pending wave and starts the countdown at 5 again. Writing the wave that is already selected goes through the same steps, so it cuts the sound too.

**The switch.** The pending wave becomes the selected one, the new model is entered (below), and then its words are built as for a program load: the wave's chain words and bend words (section 3), and the model's recompute of all decrements and coefficients (section 10) from the stored peak values and Dec Lo weights.

**Model memory and entry.** Each tone model has its own state per channel, and it keeps that state while another model is selected. The models are: A1, A2, A3, A4, A5, A6 (one each), t1, r1/r2 (shared), F1/F5/F6 (shared), F2/F3/F4/C3 (shared), C1/C2 (shared), H1, and the 16-partial bank (H2 to H7, P1 to P4, d1 to d11). Entering a model clears only:

| Model | Cleared on entry |
|---|---|
| A1 | punch and body amplitudes |
| A2 to A6 | punch and body amplitudes, timbre envelope |
| t1 | punch amplitude and the two body amplitudes |
| r1, r2 | punch amplitude, the ten partial amplitudes, timbre envelope |
| F1, F5, F6 | both amplitudes, timbre envelope, the three oscillator phases |
| F2, F3, F4, C3 | the six amplitudes, timbre envelope, the six oscillator phases |
| C1, C2 | amplitude, timbre envelope |
| H1 | punch amplitude and the two partial amplitudes |
| partial bank | punch amplitude, the body and the 15 partial amplitudes |

Each cleared amplitude or envelope is cleared as a whole 32-bit value (hi and lo). Everything else comes back as the model left it the last time it was selected on this channel: phases, filter and DC-blocker states, block exponent, the timbre envelope's peak and attack state, the strike levels and peaks of the last hit, t1's hold counters. So A2 to A4 and back to A2 returns A2's own filter states, not A4's. Before a model was ever selected on a channel it holds its power-on state, which is the state a program load starts from (the C1/C2 square phases, for example, start at 7, 1229, 2351, 3433, 4567, 5669). Much of this is inaudible because the amplitudes are cleared and a hit into silence restarts the sine phases (section 8.1), but not all of it: with one shared state for A1 to A6, or for H1 and the bank, the output after a switch differs from the original's.

**Program load.** In the original a program load writes Wave through the same path, so the switch comes 21 to 27 ms after the load. The reference renderer and the comparison tools load a program with the switch completed at once, before the other parameters are applied, so those act on the new model; Syd Drums' engine does the same in reference mode (src/core/API.md). The order matters: entries a wave leaves unwritten, such as the time words of partials 14 and 15 on P4, keep what the previous model computed, and they would differ if the old model saw the new program's Decay or Timbre first.

**Normal mode.** Wave is a hit-shaping parameter (latched at note start, README reference mode item 5), but the fade is part of the sound of a wave change, so normal mode keeps it, with three changes for automation:

- A change only counts when the value differs from the wave that is set or pending. Re-sending the same value does nothing (in the original it cuts the sound).
- The switch comes a fixed 1016 frames (26.7 ms, the original's longest delay) after the change, independent of any clock phase, so the same automation always gives the same transition.
- A hit before that time completes the switch at once and plays the new wave. Edits of Decay, Dec Lo, Timbre or Timb Dec during the countdown keep the fade going instead of rebuilding the old note's decrements.

## 3. Pitch

### 3.1 Pitch index

i = clamp(Pitch + o, 0, 255), with o = 2 * (note - 60) when the channel is in chromatic mode (decision 4; the played MIDI note sets the pitch, Pitch 120 = keyboard tracking) and o = 0 otherwise. One index step is half a semitone for all waves except C1/C2 (linear) and C3 (64 steps per octave).

Note: the pitch-dependent timbre filter key of the analog family (tone-analog.md) uses the Pitch parameter, not this index.

### 3.2 Base increment b(i)

Three 256-entry tables. Each formula regenerates the original table exactly; none of them has a rounding tie.

| Waves | Base increment |
|---|---|
| A1 to A6, t1, r1, r2, F1 to F6, all partial waves | b = round(65536 * 440 * 2^((i/2 - 69)/12) / Fs) |
| C1, C2 | b = round(224 + 800 * i / 255) (linear in frequency: 130.2 Hz + 1.82 Hz per step) |
| C3 | b = round(65536 * 440 * 2^(-5/12) * 2^(i/64) / Fs) (329.63 Hz * 2^(i/64)) |

Reference values of the first formula: i = 0 gives 14 (8.14 Hz), i = 120 gives 450 (261.52 Hz), i = 138 gives 757 (439.93 Hz), i = 255 gives 22217 (12,911 Hz).

The interface shows the pitch as the note name of Pitch/2 plus the frequency of b (for C1/C2 and C3 the note name is not meaningful; show Hz only).

### 3.3 Phase increments

Every 32 samples (and once at each hit, section 14) the channel recomputes up to 16 phase increments in one running accumulator. In words: the fundamental is the base increment bent by the bend envelope and multiplied by the pitch punch; each further oscillator adds a step to the previous one, scaled by the wave's Spectra term. In integer form, with the bend word Be, the bend shift s (3.5), the punch word Pp (3.6) and the wave's coefficient words S1, T2, a_1..a_15 (table below):

1. A = ((Be·b) >> s) + W(b); f0 = rs(A).
2. A = A + f0·Pp; if A < 0 then A = 0. inc_0 = rs(A).
3. A = A + b·a_1; u = rs(A); u = rs((S1·u) >> -5); A = A + W(u); u = rs(A); A = A + T2·u; inc_1 = rs(A), or 0 if A < 0.
4. For k = 2..15: A = A + u·a_k; u = rs(A); A = A + T2·u; inc_k = rs(A), or 0 if A < 0.

The accumulator is never rounded; only the multiplicand u is. Every increment saturates at 32767 (an oscillator pushed above Fs/2 sits at Fs/2 and aliases instead of being removed). This reproduces all 336 firmware increments of tone-partials.md section 9 and 3000 random states with bend and punch against the reference (`spec_tone_incchain.py`).

| Family | S1 | T2 | a_1..a_15 | Increments used |
|---|---|---|---|---|
| A1 to A6, F1 to F6, C3 | 0 | 0 | 0 | inc_0 (A2 to A5 derive their second oscillator themselves) |
| t1 | Shift(Spectra) | 0 | a_1 = 32767 | inc_0, inc_1 |
| r1, r2 | 0 | 0 | wave steps (tone-tbridge-ring.md 5) | inc_0..inc_9 |
| C1, C2 | 0 | 0 | wave steps (tone-cymbal.md 2) | inc_0..inc_5 |
| partial bank, overtone-shift waves | Shift(Spectra) | 0 | wave steps | inc_0..inc_(N-1) |
| partial bank, stretch waves | 0 | stretch(Spectra) | wave steps | inc_0..inc_15 |

Shift(s) = round(1024 * (2^((s - 50)/24) - 1)) (exact, -782..3192) and stretch(s) are defined in tone-partials.md section 3. For a 14-partial wave the words a_14, a_15 keep whatever an earlier wave left there (tone-partials.md 5).

Without bend and punch, u_k is the k-th oscillator before the stretch, so for the families with T2 = 0 the ratios are r_1 = (1 + a_1/32768)(1 + S1/1024) and r_k = r_(k-1) (1 + a_k/32768). Bend and punch enter partial 1 as an added amount (f0 + b * a_1), so a bend moves the overtones by fewer octaves than the fundamental. This is how the original behaves.

### 3.4 Bend depth

The Bend parameter selects a pseudo-float (e, m), here with the value convention B = m / 32768 * 2^(10 - e). At a full-velocity hit the start pitch ratio is 1 + B. With u = |raw - 50| / 50:

    1 + B = 2^(9 * u^1.551)     for raw > 50   (up to 9 octaves, raw 100: B = 511)
    1 + B = 2^(-4 * u^1.55)     for raw < 50   (down to 4 octaves, raw 0: B = -15/16)
    raw 50: (e, m) = (0, 0)

The pair is m = round(B * 32768 * 2^(e - 10)), with e chosen so that 16384 <= |m| <= 32767 but never above 16 (raw 49 and 51 sit at e = 16 with a smaller mantissa). This regenerates all 101 pairs exactly. Check values (raw: B): 0: -0.9375, 25: -0.612, 30: -0.488, 40: -0.205, 45: -0.075, 55: +0.19, 60: +0.672, 70: +3.51, 80: +15.9, 90: +81.5.

Family rules applied when the Bend value or the wave changes:

- **C1, C2**: a positive mantissa is replaced by pf_mul((e, m), (0, 528)), that is B * 528/32768 = B / 62.06. The research note's "528/32768 times 2" counts the factor 2 of the fractional product, which the pseudo-float multiply removes. Down-bends are unchanged.
- **C3**: if W(m) >> e exceeds W(Limit(i)), then (e, m) = (0, Limit(i)). Limit(i) = round(32 * (32768 / b_C3(i) - 1)) (exact), which caps the start frequency just below Fs/2. Here i is the Pitch parameter itself, without the chromatic offset of 3.1, and the rule is applied again whenever Pitch is written, not only Bend and the wave (checked against the reference).
- All other waves: no limit (decision 10; the original's limit for these waves never takes effect).

### 3.5 Bend envelope

The bend envelope is a 32-bit value (eb : eblo) with its own exponent counter cb (0..16), so a long glide keeps 15-bit resolution.

- **At a hit:** if v >= (eb >>> cb), then eb = v and cb = 0; otherwise nothing changes. Once cb has reached 16 the held value reads as 0, so every hit re-arms the envelope with its own velocity. (An earlier version of this spec said a fully decayed envelope was only re-armed by a velocity at least as large as the raw doubled word. That came from an error in the emulator the spec was checked against; the original re-arms on every such hit, so a soft hit after a long pause gets its full bend.)
- **Every 32 samples:** exponential step of (eb : eblo) by k = BendCoef(Bend Time) (section 1.1), then Be = qmul(m, eb) and the increments of 3.3 are recomputed with s = min(cb + e - 10, 16).
- **Every 256 samples:** if cb < 16 and eb < 16384: eb = 2 * eb (upper word only) and cb = cb + 1.

At a hit Be is formed the same way from the new eb before the increments are computed.

BendCoef(t) = round(1654.93 - 32.771 * t + 24876.17 * 0.831761^t) for t = 0..50 (fitted, but within 0.483 of every entry, so the rounded formula is exact). Time constant tau = -32 / (Fs * ln(1 - k/65536)): 1.6 ms at 0, 10 ms at 10, 20 ms at 15, 50 ms at 25, 150 ms at 40, 2.9 s at 50.

### 3.6 Pitch punch (Punch = PUP or Pdn)

For the first period of the fundamental after a hit, inc_0 is multiplied by (1 + Pp/32768) with Pp = qmul(d, v4), v4 = qmul(v2, v2), v2 = qmul(v, v), d = 32767 (PUP, up to an octave up) or -16384 (Pdn, up to an octave down).

- At a hit: counter c = 2048 for PUP and Pdn, 0 otherwise; Pp = qmul(d, v4) if c != 0, else 0.
- Every 32 samples, before the increments: c = c - inc_0, where inc_0 is the stored increment from the previous computation (so the punched value while the punch is active); if the result is negative, c = 0. Then Pp = qmul(d, v4) if c != 0, else 0.

Since 2048 * 32 = 65536, the punch lasts about one period of the punched fundamental, rounded to whole 32-sample blocks. L1 to L3 and OFF give d = 0.

## 4. Velocity terms

| Term | Integer form | Used for |
|---|---|---|
| v | trigger word | amplitude target of analog, cymbal and timbre envelopes, bend envelope |
| h = v/2 | v >> 1 (arithmetic) | strike amplitude of sine-based models |
| v^2 (strike form) | rs((h·h) >> -1) | punch share of sine-based models (section 8.1) |
| v^4 | qmul(qmul(v, v), qmul(v, v)) | pitch punch |
| v/4 | added as W(v) >> 2 | soft re-hit of analog and cymbal envelopes and timbre envelopes |
| Dec Lo weight | section 5.5 | Dec Lo crossfade |

## 5. Amplitude envelope

Every model's amplitude has two parts: a **punch part** P (Punch L1 to L3) that falls linearly and fast, and a **body part** D that follows the Decay setting. Both are 32-bit values (section 1.1).

### 5.1 Punch levels

| Punch | OFF | L1 | L2 | L3 | PUP | Pdn |
|---|---|---|---|---|---|---|
| Pamt (Q15) | 0 | 6759 (0.2063) | 16384 (0.5) | 32767 (1.0) | 0 | 0 |

How Pamt enters the hit level differs per family (analog: P = qmul(D, Pamt) with gain 2P + D; sine voices: section 8.1; C1/C2 ignore L1 to L3).

### 5.2 Rate tables

Three 51-entry tables indexed by Decay (or Dec Lo - 1), shared with the noise envelope:

- **exponential index** XI[d] and **linear slope** LS[d]: defined exactly in [envelopes.md](envelopes.md) section 2, "Time tables".
- **exponential coefficient table** K[0..1024], read interpolated as K<x>: also in envelopes.md section 2.
- **punch rate table** PunchRate(d) = round(2^32 / (Fs/2 * Tp(d))) with Tp(d) = 2 ms + 198 ms * (2^(0.08 d) - 1) / 15. Exact for all 51 entries. Tp is 2 ms at 0, 12 ms at 10, 29 ms at 20, 42 ms at 25, 59 ms at 30, 110 ms at 40, 200 ms at 50.

How each family turns them into per-tick decrements:

| Family (tick) | Punch decrement | Linear body rate R(d) | Exponential index scale |
|---|---|---|---|
| other Fs/2 models: A1 to A6, F1 to F6, C3 | mul32x16(PunchRate >> 1, P0) | LS[d] >> 1 | x as is |
| H1 and t1 (Fs/2) | mul32x16(PunchRate >> 1, P0) | LS[Decay] >> 1, but LS[Dec Lo - 1] not halved | x as is |
| partial bank (Fs/4) | mul32x16(PunchRate, P0) | LS[d] | rs(x-ACC, 1) (halved) |
| r1, r2 (Fs/4) | mul32x16(PunchRate, P0) | LS[d] | halved |
| C1, C2 (Fs/4) | none (no punch part) | LS[d] | halved |

P0 is the punch part at the last hit. The tick rate and the halving cancel, so all families have the same decay times except where the table says otherwise (on H1 and t1 the Dec Lo share of an L decay runs twice as fast as on other waves, a quirk of the original). The family files give the exact recompute.

### 5.3 Body decay, type E (exponential)

Per tick, exponential step by c = K<x>, x = the velocity-weighted decay index (5.5), halved for the Fs/4 families. T60 of the body at full velocity:

| Decay | 0 | 10 | 20 | 25 | 30 | 35 | 40 | 45 | 47..50 |
|---|---|---|---|---|---|---|---|---|---|
| T60 | 7.6 ms (Fs/2 models), 14 ms (Fs/4 models) | 0.12 s | 0.47 s | 0.85 s | 1.49 s | 2.64 s | 4.75 s | 7.9 s | 11.9 s |

From Decay 47 up c sits at its minimum of 2. Exponential decays never reach zero by themselves.

### 5.4 Body decay, type L (linear)

Per tick, linear step by the decrement mul32x16(R, D0) (two terms with Dec Lo, 5.5), D0 the body at the last hit. The time to zero does not depend on the start level: 2 ms at Decay 0, 71 ms at 10, 0.28 s at 20, 0.50 s at 25, 0.88 s at 30, 2.68 s at 40, 8.0 s at 50.

### 5.5 Dec Lo crossfade

The weights are fixed at the hit:

- Dec Lo OFF (raw 0): w_hi = 32767, w_lo = 0.
- Dec Lo on: x = max(0, v - 8192); x = rs((x·21845) >> -1); w_hi = qmul(x, x); w_lo = 32767 - w_hi. This is ((v - 0.25)/0.75)^2, the same weights wD/wL as the noise envelope ([envelopes.md](envelopes.md) section 3).

Mixed quantities, with Td = XI[Decay], Tl = XI[Dec Lo - 1] and the family's rates Rd, Rl:

- E index: x-ACC = w_hi·Td + w_lo·Tl; x = rs(x-ACC) (Fs/2 families) or rs(x-ACC, 1) (Fs/4 families).
- L decrement: mul32x16(Rd, qmul(w_hi, D0)) + mul32x16(Rl, qmul(w_lo, D0)), stored with store32.

Raw Dec Lo 0 only switches the weights; the Dec Lo table values keep the last non-OFF setting. The punch decay always uses Decay.

Before the first hit both weights are 0, and until Dec Lo is set to a value other than OFF its table words are Tl = 0 and Rl = 2^31 - 1 (power-on state). Both only show in the decrements of a channel that has never been hit; the weights also use the trigger velocity v on a softer re-hit (not the soft re-hit peak that the noise envelope uses), checked against the reference.

### 5.6 Who updates where

| Family | Envelope rate | Notes |
|---|---|---|
| A1 to A6, t1, F1 to F6, C3, H1 | Fs/2 | |
| other partial waves, C1, C2, r1, r2 | Fs/4 | the rates of 5.2 compensate, so decay times equal the Fs/2 models |

The earlier reading that r1/r2 amplitude decays run twice as long is wrong: their linear rates are not halved and their exponential index is halved, exactly like the partial bank. Their timbre envelope does run slower (section 6).

### 5.7 Block exponent

Most models keep their amplitudes as 16-bit words that share one block exponent n (0..16). Every 256 samples (section 14), if n < 16 and every checked amplitude word is below 16384, the model doubles those words (16-bit shift, low words untouched), doubles its 32-bit linear decrements (shifted as a 40-bit value with the upper word saturating) and the filter states it lists, and increments n. The output stage shifts its sum right by n, so the sound is unchanged apart from rounding. At a hit the model reads its old amplitudes as word >>> n (or shifted in the accumulator), shifts filter states right by n (arithmetic), and sets n = 0. In a fully decayed channel (n = 16) every amplitude read with >>> comes out as 0 and every filter state becomes 0 (-1 for a state that was negative). Which values take part, and whether the step runs in L mode, differs per model and is listed in each family file.

n is also the "how far has the previous sound decayed" measure of the random variation (section 11): n steps mean about n * 6 dB.

## 6. Timbre envelope

Models that use Timb Env and Timb Dec drive them from a timbre envelope e, a 32-bit value (e : elo).

- **At a hit:** if v >= e the new peak is v, otherwise the peak is rs(W(e) + (W(v) >> 2)) (e + v/4, saturating).
- **Decay:** exponential step per tick by the coefficient Ct = K[k], k = rs(XI[Timb Dec]·1024), a direct read of the exponential coefficient table:

| Families | Tick | Index |
|---|---|---|
| A2 to A6, F1 to F6, C3 | Fs/2 | k >> 1 |
| r1, r2, C1, C2 | Fs/4 | k |

  T60 of e for the Fs/2 families: Timb Dec 0: 7 ms, 10: 53 ms, 25: 0.42 s, 50: 5.9 s. The Fs/4 families use twice the tick interval and, from Timb Dec 3 up, about half the coefficient, so they decay up to four times slower: 13 ms, 0.24 s, 1.7 s, 23.8 s.
- **Attack:** the analog family (except A3) and r1/r2 rise linearly from the current e to the peak, by 1721 per Fs/2 tick (A2, A4, A5, A6) or 3441 per Fs/4 tick (r1, r2), compared unsigned with the peak; on reaching it e = peak and the decay starts. That is 1.0 ms from 0 to full. A3, the FM waves and C1/C2 set e to the peak at once.

The partial bank and t1 use Timb Env and Timb Dec at the hit only, without a running envelope.

## 7. lin() and the Q15 squares

lin(x) = 655 * x for x < 50 and lin(50) = 32767. lin2(x) = qmul(lin(x), lin(x)). The partial bank uses round(655.36 * x) for Timbre (tone-partials.md 4).

## 8. Retrigger: hits while the channel still sounds

Nothing in the tone section is reset on a hit. Oscillator phases continue unless a model's rule moves them; envelopes continue from their current level and take the new hit by the family's rule; the Dec Lo weights and decrements are recomputed from the new hit.

### 8.1 Strike of a sine voice

A1, t1 oscillator 0, r1/r2 partial 0, every FM carrier and partial 0 of the partial bank start a hit the same way. Inputs: v, Pamt p, a weight word w, the current punch and body words (P, D) and block exponent n, the oscillator phase theta and a cap M (both from the family file).

1. h = v >> 1; v2 = rs((h·h) >> -1).
2. A = (p·v2) >> -1; num = rs(A, 2).
3. A = A + Wt; den = rs(A, 2). Wt = W(h) (A1 and the FM chain, where w is exactly 1.0) or w·h (all others).
4. C = rs(((W(P) >> -1) + W(D)) >> n, 2): the current level (2P + D)/4.
5. (theta, N) = merge_half(den, C, theta, M) (8.2).
6. q = divf(num, den); P = rs((q·N) >> -1); D = rs((W(N) - q·N) >> -2); n = 0.

In real terms the target is (p v^2 + w v/2)/4 in units of (2P + D)/4, the merge combines it with what is still ringing, and the result splits into a punch share q = p v^2 / (p v^2 + w v/2) and a body share. A hit into silence gives N = den and theta = 0.

### 8.2 Sine merge

The merge treats a hit as adding a new sine of amplitude N at phase 0 to a ringing sine of amplitude O and phase theta (16-bit). The result is one sine of amplitude A at a new phase. Two variants exist; they differ only in the angle used for the cosine and in one test.

1. d = |N - O|' (one's complement when O > N); m2 = N ⊕ O ⊖ d (about 2 * min(N, O)).
2. Cosine index: half variant j = (floor(theta_s / 2) mod 65536) >> 6; full variant j = (floor(theta_s * 65535 / 65536) mod 65536) >> 6, theta_s = theta read signed. c = |s[512 + j]|', s the sine table of section 13. This is |cos(theta/4)| (half) or |cos(theta/2)| (full) for theta in (-pi, pi].
3. A = rs(m2·c + W(d)), with m2 and c read as signed words (m2 wraps negative when both amplitudes exceed 16383); if A >= M then A = M; if A = 0 then A = 1.
4. y = qmul(O, s[theta >> 5]) (truncated table read); r = divf(y, A) (y may be negative here: divf then truncates towards zero, and an overflow gives 32767).
5. phi = asin[512 + floor(r / 64)], from the arcsine table of section 13.
6. Half variant only: if O <= 260, return (phi, A).
7. If |theta_s|' >= 16384: phi = rs(W(c2) - W(phi)) with c2 = -32768 when phi < 0, else 32767 (the other branch, pi - phi).
8. Return (phi, A).

A ≈ |N - O| + 2 min(N, O) |cos(.)| approximates the magnitude of N + O e^(i theta): exact for theta = 0 and N = O, and |N - O| at theta = pi for the full variant.

| Where | Variant | Cap M |
|---|---|---|
| A1, FM chain | half | rs((W(32767) + 2·(p·32767)) >> 2) |
| FM stack voice k | half | rs((W(w_k) + 2·W(p)) >> 2) |
| partial 0 of the bank, t1 oscillator 0, r1/r2 partial 0 | half | rs((32767·w + 2·(p·32767)) >> 2), w = b_0, w0 or w_0 |
| partial 1 of the bank, t1 oscillator 1 | half | 32767 |
| partials 2 and up of the bank, r1/r2 partials 1 to 9 | full | 32767 |

(For the last two rows N is rs(S_k·h) or rs(w_k·h) and O is the old word >>> n; the new amplitude replaces the old one directly, see the family files.) The research notes described the same helper with three different divisors because they counted the angle in different units; the table above is what the code does.

## 9. Mix tone gain

The Mix parameter belongs to [effects-and-output.md](effects-and-output.md) section 1. The tone model applies its tone gain word as its last multiplication (a mul32x16 on the model's accumulator, see the family files):

    G = 32767                       for Mix > 20
    G = qmul(lin20, lin20)          for Mix <= 20, lin20 = 1638 * Mix (Mix < 20), 32767 (Mix = 20)

Mix 20 therefore gives 32766 and Mix 21..40 give 32767. G is written when the parameter changes and read every sample; it is not smoothed. FM stack waves multiply it once more by 10922 (1/3, tone-fm.md 4) and A2, A4, A6 by 23198 (1/sqrt(2), tone-analog.md 7), each as a qmul.

## 10. Mute group choke and live edits

**Choke.** When a mute-group hit chokes a channel ([voice.md](voice.md) section 7), the original runs a kill routine for every tone family on that channel (all of them, whatever wave is active; checked by running each routine in the reference emulator, `spec_tone_choke.py`). Each one sets, for its model:

- every 32-bit linear decrement (the punch part and all linear body rates) to 0x00800000, that is 128 per tick in the amplitude word;
- every exponential coefficient to 1024, that is 1/64 per tick.

The Decay type flag is not changed, so the body keeps its type: E fades by 1/64 per tick (time constant 3.4 ms at Fs/2, 6.7 ms at Fs/4; -60 dB after 23 ms or 46 ms), L falls by 128 per tick (at most 13.4 ms from full scale at Fs/2, 26.9 ms at Fs/4). The punch part always falls linearly. Unlike the noise envelope there is no combined exponential plus linear term. The timbre envelope, the filters, the phases, the block exponent and t1's hold counters are untouched; the block-exponent step keeps running and doubles these decrements as usual. The next hit recomputes all decrements from the program values.

**Live edits.** In the original the parameter handlers write the model's fields at once, so these act on a sounding note: Spectra, Pitch, Bend, Bend Time (next 32-sample update), Timbre, Timb Env and Timb Dec through the filter and index terms, and Decay type (read at the next tick). The handlers of Decay, Dec Lo (any value except OFF), Timbre and Timb Dec also call the model's recompute: all decrements and exponential coefficients are rebuilt from the peak values and Dec Lo weights of the last hit, together with the partial bank's per-partial decay table. This happens on every write, also when the value does not change. Decay type, Dec Lo OFF, Timb Env, Punch, Pitch, Spectra, Bend and Bend Time do not rebuild anything (checked against the reference). A rebuild after the block exponent has doubled the decrements (section 5.7) replaces them by their undoubled values, so the rest of that note decays more slowly; this is the original's behaviour and only happens in reference mode, where edits act on a sounding note. A Wave write goes through the deferred switch of section 2.1 even with the same wave, so the model is re-entered (amplitudes cleared) 21 to 27 ms later. Fixed at the hit: strike amplitudes, the partial bank's strike levels and random weights, the t1 crossfade weights, the Dec Lo weights, the punch share and the merged phases. In normal mode Syd Drums latches hit-shaping parameters at note start (README, reference mode item 5).

## 11. Per-hit random variation

The partial bank, r1/r2, F3, F4 and C3 vary their partial or voice levels on every hit. The original draws from one linear congruential generator shared by all channels and other code, so the exact sequence depends on the whole history of the instrument. Syd Drums keeps the effect but uses its own generator (decision 10); only the statistics need to match.

**Generator.** One xorshift32 state per channel:

    x ^= x << 13;  x ^= x >> 17;  x ^= x << 5;      (32-bit unsigned)
    r = (int16)(x >> 16)                              (signed, -32768..32767)

The state is seeded at engine reset with a fixed non-zero value per channel (for example 0x12345678 + channel number * 0x9E3779B9, never 0), so offline renders repeat exactly.

**Depth.** J = 32767 - (32767 >> n), with n the block exponent of section 5.7 at the hit. n = 0 (a hit right after another, and the first hit after reset) gives no variation; n = 15 and n = 16 (a channel that has decayed by 90 dB or more) give the full depth. So isolated hits in a sparse pattern are varied as much as possible. (An earlier version of this spec gave J = 0 for n = 16. That came from an error in the emulator the spec was checked against, which wrapped the shift count; the original varies these hits fully.) Each varied level is formed as q = qmul(J', r) and then (q >> 1) + 16384 multiplies the nominal level, so the level ranges over 0.5 to 1.5 (or 0.75 to 1.25 for half depth) of nominal; the family files give J' and the exact product.

**Draw count.** Every hit draws a fixed number of values whatever J is: partial bank N - 1 (also H1, whose depth is always 0), r1/r2 9, the FM stack waves 2 (also F2, whose depth is 0).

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

## 13. Shared sine source and arcsine table

**Sine table.** One 2049-entry table s[0..2048], one cycle over 2048 entries, s[2048] = s[0] = 0:

    s[n] = min(32767, floor(32768 * sin(2 * pi * n / 2048)))   for n = 0..512
    s[1024 - n] = s[n];  s[1024 + n] = -s[1024 - n]

The negative half is the mirror of the positive one, so s[1536] = -32767. This regenerates the original exactly (`spec_tone_tables.py`). The table is shared by every sine oscillator, the click chirp, the ring-modulation distortion and the LFOs.

**Read modes.** The 16-bit phase splits into an 11-bit index (phase >> 5) and a 5-bit fraction (phase & 31):

- Interpolated: s<phase> as defined in section 1.1. No wrap is needed because of the extra entry s[2048].
- Truncated: s[phase >> 5].

**Cosine.** The merge (8.2) reads s[512 + j] for j = 0..1023 as a cosine.

**Arcsine table.** 1024 entries, centre 512: asin[i] = round(65536 / (2 * pi) * asin((i - 512) / 512)) in phase units (16384 = a quarter cycle). Exact.

## 14. Scheduling

The engine's frame grid ([README.md](README.md)) runs one task group per frame boundary. For the tone models:

| Group (channel counter n after the increment) | Tone tasks, in this order |
|---|---|
| n odd (Fs/2) | envelope tick of the Fs/2 models (punch part, timbre envelope and filter coefficient where present, body) |
| n ≡ 2 (mod 4) (Fs/4) | envelope tick of the Fs/4 models; A5 highpass coefficients |
| n ≡ 8 (mod 16) (Fs/16) | oscillator helpers (A2 to A6 reciprocals, A2 to A5 mix smoother, t1 periods), then note starts |
| n ≡ 16 (mod 32) (Fs/32) | bend envelope step, pitch punch counter, bend word, phase increments (3.3 to 3.6) |
| n ≡ 128 (mod 256) (Fs/256) | bend envelope doubling, then the model's block-exponent step |

Within one frame the audio stage of every channel runs first (using the phases and amplitudes left by the previous boundary), then the task group.

**Note start order.** At a hit: the velocity terms and the pitch punch counter (3.6), then the model's strike (family file), then the bend envelope test (3.5) and a fresh computation of the phase increments, then the noise envelope restart. In chromatic mode the original writes the note offset when the MIDI message arrives, before the note start, so an Fs/32 update in between already uses the new pitch with the old bend and punch state ([voice.md](voice.md) reference mode).

## 15. Remaining gaps (common)

- **G-C1** Two details of the original's multiply and divide instructions are taken from documentation (README gap 1). In the tone models they change only the lowest bit of mul32x16 products and divf results, with one exception: the start pitch of the t1 sweep (3x under the reference's reading, 2x otherwise, tone-tbridge-ring.md 4).
- **G-C2** (closed) The Timb Dec factor table (tone-partials.md 5) and **G-C3** (closed) the C1/C2 resonator pairs (tone-cymbal.md 4) are now exact: a fit plus a short list of one-step corrections each.
