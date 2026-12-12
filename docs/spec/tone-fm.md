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

**Pitch.** F1 to F6 use the base increment b of tone-common 3.2 (first formula, exact); C3 has its own exact curve, b = round(65536 * 329.63 Hz * 2^(i/64) / Fs) (64 steps per octave, i = 0 is E4). All operators follow inc0, the bent and punched fundamental of tone-common 3.3.

**FM ratio.** Ratio(s) = round(1024 * 2^((s - 50)/12)) (semitone steps, Spectra 50 = 1:1, exact). Values: s = 0: 57 (0.0557), 38: 512 (0.5), 50: 1024, 62: 2048, 99: 17358 (16.95). Display suggestion: Ratio/1024 with three decimals.

**Index.** Tl = lin2(Timbre), TEl = lin2(Timb Env) (tone-common 7), e = the timbre envelope (tone-common 6: set to the peak at the hit, no attack; decay per Fs/2 tick with Ct = K[rs(XI[Timb Dec]·1024) >> 1]; T60 7 ms at Timb Dec 0, 0.42 s at 25, 5.9 s at 50). An index word I turns into a frequency deviation of I/32768 * Fs/2, that is an increment term I·sin(modulator).

**Operators.** Each operator is a 16-bit phase accumulator read before it advances. Carriers read the sine table interpolated, modulators truncated (tone-common 13). Operator phases run freely; only a carrier's phase is changed, and only at a hit (section 5). Selecting an FM wave clears its phases, amplitudes and timbre envelope (the chain keeps its DC-blocker state and block exponent).

**Carrier amplitude.** Each carrier has a punch part A1 and a body part A2 (32-bit envelope values), set at a hit by the sine-voice strike of tone-common 8.1 (P = A1, D = A2) and decayed every Fs/2 tick: linear step of A1 by r1, exponential step of e, then linear step of A2 by r2 (type L) or exponential step by kexp (type E). Decrements, recomputed at every hit and parameter change from the start values A1i, A2i:

    r1   = store32(mul32x16(PunchRate(Decay) >> 1, A1i))
    r2   = store32(mul32x16(LS[Decay] >> 1, qmul(w_hi, A2i)) + mul32x16(LS[Dec Lo - 1] >> 1, qmul(w_lo, A2i)))
    kexp = K<rs(w_hi·XI[Decay] + w_lo·XI[Dec Lo - 1])>

In real terms the target of a hit is T = (p v^2 + w v/2)/4 in units of (2 A1 + A2)/4, p = Pamt (0, 0.2063, 0.5, 1.0 for OFF, L1, L2, L3; PUP and Pdn give 0), w = 1 for the chain and the voice weight for the stack; the punch share q = p v^2 / (p v^2 + w v/2) falls linearly in the punch time and the rest follows the E or L decay.

**Block exponent** (Fs/256): only in E mode; when n < 16 and every A1 and A2 word is below 16384, the r1 decrements (40-bit shift, upper word saturating) and the A1, A2 upper words are doubled and n = n + 1.

## 3. Chain: F1, F5, F6

**Per-wave words** (design data of the three waves): c0..c4 =

| Wave | c0 | c1 | c2 | c3 | c4 |
|---|---|---|---|---|---|
| F1 | 0 | 32767 | 0 | 16384 | 0 |
| F5 | 8192 | 32767 | 16384 | 0 | 32767 |
| F6 | 8192 | 32767 | 24576 | 16384 | 0 |

    R1 = rs((c2·Ratio) >> -1)            operator 1 ratio * 1024
    R2 = rs((c3·Ratio) >> -1) ⊕ (c4 >> 4)
    I1 = qmul(Tl, c0), I1e = qmul(TEl, c0), I2 = qmul(Tl, c1), I2e = qmul(TEl, c1)

So F1: operator 1 silent, operator 2 at Ratio; F5: operator 1 at Ratio, operator 2 fixed at 2047/1024; F6: operator 1 at 1.5 * Ratio (rounded once), operator 2 at Ratio; F5 and F6 drive operator 2 with a quarter of the index.

**Per sample:**

1. i1 = rs((inc0·R1) >> -5); o1 = ph1; ph1 = ph1 ⊕ i1.
2. B = (inc0·R2) >> -5; s1 = s[o1 >> 5]; B = B + s1·I1 + s1·rs(e·I1e); o2 = ph2; ph2 = ph2 ⊕ rs(B).
3. s2 = s[o2 >> 5]; B = (s2·I2 + s2·rs(e·I2e)) >> 5; B = B - z·(-32242); z' = rs(B); B = ((z·(-32505) + z'·32505) >> -5) + W(inc0); i3 = rs(B); z = z'; o3 = ph3; ph3 = ph3 ⊕ i3.
4. s3 = s<o3>; B = (s3·A1) >> -1 + s3·A2; B = (B >> n) >> 2; out = mul32x16(B, G) >> -1.

Step 3 is a DC blocker on operator 2's output, HP(z) = (32505/32768) (1 - z^-1) / (1 - (32242/32768) z^-1) with a 16-bit rounded state (corner about 97 Hz), so the carrier's average pitch stays put. The two index terms are separate products, so in the chain Tl + e * TEl is not limited to 1.0 (up to 2.0).

**Hit.** e = v if v >= e, else rs(W(e) + (W(v) >> 2)); Dec Lo weights; then the sine-voice strike (tone-common 8.1) with Wt = W(h) (w exactly 1.0), cap rs((W(32767) + 2·(p·32767)) >> 2) and the carrier phase ph3; A1i = A1, A2i = A2; n = 0; decrements.

In real terms y = 2 * G * carrier; a full-velocity hit without punch peaks at 2 * (1/2)/4 = 0.25 of full scale.

## 4. Stack: F2, F3, F4, C3

**Per-wave words** (design data): d2, d3 (Q14 voice factors, voice 2 built on voice 1's rounded increment), the modulator ratio word and the random depth word:

| Wave | d2 | d3 | Modulator ratio | Depth | Resulting voice tunings |
|---|---|---|---|---|---|
| F2 | 16527 | 16103 | Ratio(s) | 0 | 1, 1.00873 (+15.0 cents), 0.99143 (-14.9 cents) |
| F3, C3 | 23527 | 6103 | Ratio(s) | 8192 | 1, 1.43597 (+626 cents), 0.53490 (-1083 cents) |
| F4 | 8384 + 160 * s | 32384 - 320 * s | 1024 | 8192 | s = 0: 1, 0.5117, 1.0114; s = 50: unison; s = 99: 1, 1.4785, 0.0635 |

**Per sample:**

1. I = rs(W(Tl) + e·TEl) (saturates at 32767).
2. base_0 = inc0; base_1 = rs((inc0·d2) >> -1); base_2 = rs((base_1·d3) >> -1).
3. For voice k = 0, 1, 2: im = rs((base_k·ratio) >> -5); om = phm_k; phm_k = phm_k ⊕ im; oc = phc_k; phc_k = phc_k ⊕ rs(s[om >> 5]·I + W(base_k)); c = s<oc>; voice 0 adds (c·A1_0) >> -1 + c·A2_0, voices 1 and 2 add c·A1_k + c·A1_k + c·A2_k.
4. B = (B >> n) >> 4; G3 = qmul(G, 10922); out = mul32x16(B, G3) >> -4.

No DC blocker. In real terms y = (4/3) * G * (sum of the three carriers); a full-velocity hit without punch peaks at (4/3) * 3 * (0.5/2)/4 = 0.25 of full scale.

**Voice weights** (at each hit, 2 draws): J as tone-common 11; Jw = qmul(J, depth); wv_0 = (qmul(Jw, r_0) >> 1) + 16384, wv_1 = (qmul(Jw, r_1) >> 1) + 16384, wv_2 = 16384. So right after another hit (n = 0) all weights are 0.5, and a hit into a decayed voice varies voices 0 and 1 by up to +-0.125. The weight changes the level and the punch cap, not the pitch.

**Hit.** Voice weights; e = v if v >= e, else rs(W(e) + (W(v) >> 2)); Dec Lo weights; for each voice the sine-voice strike (tone-common 8.1) with Wt = wv_k·h, cap rs((W(wv_k) + 2·W(p)) >> 2) and carrier phase phc_k; A1i_k = A1_k, A2i_k = A2_k; n = 0; decrements per voice (one shared kexp).

## 5. Retrigger

Only the carrier phases are touched: each carrier merges its new target into its ringing sine (half variant, tone-common 8.2). Modulator phases, the DC blocker state and the timbre envelope continue; the timbre envelope takes the soft re-hit rule.

## 6. Bend limit

F1 to F6 never limit an upward bend apart from the increment clamp at 32767 (decision 10). C3 replaces a bend that would start above its limit by the limit itself (tone-common 3.4): Limit(i) = round(32 * (32768 / b_C3(i) - 1)) (exact), so the start frequency stays just below Fs/2. i is the Pitch parameter (chromatic offsets do not move the limit), and a Pitch write applies the limit again. Syd Drums keeps this C3 behaviour.

## 7. Test expectations

- F1, Timbre 0, Timb Env 0: I = 0, the output is a pure interpolated sine at inc0 (Pitch 120: 261.52 Hz), peak 0.25 * G at v = 32767 and 0.248 at MIDI velocity 127.
- F1, Spectra 50: operator 2 at inc0 (1:1); Spectra 62: 2 * inc0; Spectra 0: inc0 * 57/1024.
- F5: operator 2 at inc0 * 2047/1024 whatever Spectra is.
- F4, Spectra 50: three voices in unison, sounding like one voice at three times the voice level.
- F2, Pitch 120: voice increments 450, 454, 446.
- F2: the voice weights never vary (depth 0), whatever the generator returns.
- C3, pitch index 0: increment 567 (329.63 Hz); index 64: 1134.
- Timb Dec 25, any FM wave: the index envelope falls 60 dB in about 0.42 s.

## 8. Remaining gaps

- The lowest bit of mul32x16 and divf results (tone-common G-C1). Nothing else is open for the FM waves.
