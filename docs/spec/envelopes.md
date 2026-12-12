# Noise envelope

The noise envelope `e` of a channel drives two things only: the noise VCA and the noise filter cutoff (`noise.md`). The tone amplitude envelope (Tone Decay, Tone Decay Type E/L, Tone Dec Lo) belongs to the tone models and is described in `tone-common.md`, but it uses the time tables and the Dec Lo weights defined here.

Conventions are in `README.md`; `P(a, b)` is the fractional product as in `noise.md`. In this file `v` is the hit velocity after the velocity curve, as a Q15 word (`voice.md`), and a **tick** is one step of the Fs/2 task group (F2 = 19,042.97 Hz, 52.5 us).

## 1. Representation and timing

The envelope is kept as a block-floating value:

| Word | Meaning |
|---|---|
| `V` | 32-bit, unsigned arithmetic mod 2^32. Its top half `m = hi16(V)` (read as signed) is the **mantissa** in Q15; the low half is a fraction below the mantissa LSB |
| `sh` | exponent 0..16 |
| `k` | multiplicative step coefficient, unsigned 16-bit |
| `c` | linear step, 32-bit two's complement (in units of `V`) |
| `thr` | current segment goal (signed 16-bit), 0 during a decay |
| `gate` | hold counter in Fs/32 steps, -1 = idle |
| `cycles`, `peak`, `target` | LFO/CLP cycle counter, running cycle peak, target of the last trigger |

The envelope value is `e = m * 2^-sh / 32768`. The VCA uses `m`; the tail applies `2^-sh` (`noise.md`, section 1). Renormalisation (section 9) doubles `m` and increments `sh` while a decay is small, so long exponential decays keep their resolution down to about -186 dB.

Every segment end (attack reaching its goal, a decay reaching 0) also runs the noise filter coefficient update (`noise.md`, 5.1).

All these words are 0 when the engine is created, `gate` included (so the first Fs/32 task sets `k = 4096` on an idle channel, which has no effect while `m = 0`). The per-note values of section 5 start at 0 with `pfac = 32768`, the weights at 0.

## 2. Time tables

All tables are exact formulas: computed in double precision with `round` = round half to even, they reproduce the original's integers in every entry.

### 2.1 Decay family (Decay value d = 0..50)

One master length in ticks, as a real number:

```
tau(d) = 38.0859375 + 673.91886 * (1.1146037952^d - 1)
```

(`tau(0)` is 2 ms, `tau(50)` is 8.000 s; 71 ms at 10, 0.28 s at 20, 0.50 s at 25, 0.88 s at 30, 2.68 s at 40.) From it:

| Table | Formula | Used for |
|---|---|---|
| decay length `DL[d]` | `round(tau(d))` | LFO/CLP cycle counts |
| gate hold `GS[d]` | `round(tau(d) / 16)` | G decay hold, in Fs/32 steps |
| linear slope `LS[d]` | `round(2^32 / tau(d))` | L decay; also the tone models' linear decay |
| exponential index `XI[d]` | `min(32767, round(0.2150915 * tau(d)))` | E decay (index into `K`); also the tone models |

### 2.2 Exponential coefficient table K (1025 entries)

```
K[0] = 3500
K[i] = round(1802 / (i + 0.0278))        i = 1..1024
```

`K[i] = 2` from `i = 721` on. A decay with coefficient `K[i]` per tick falls 36 dB in about `151 * i` ticks. The tone models use the same table (`tone-common.md`).

### 2.3 Attack (Attack a = 0..50, Atk Mode Ad)

```
tau_a(a) = 4.7607421875 + 384.65847 * (1.096478190142^a - 1)     ticks, a = 1..50
AS[a]    = round(2^31 / tau_a(a))                                 a = 1..50
AS[0]    = 980612377                                              (about 2.19 ticks)
```

That is 0.25 ms + a curve reaching 2.0 s at a = 50: 2.2 ms at a = 1, 31 ms at 10, 0.18 s at 25, 0.78 s at 40. `AS[0]` is a design constant of the original, not on the curve.

### 2.4 Cycle period (Rate a = 0..50, LFO and CLP modes)

```
f(a)  = 15 + 185 * (1.05^a - 1) / (1.05^50 - 1)      Hz, 15.0 at a = 0 to 200.0 at a = 50
r[a]  = round(2^31 * f(a) / F2)                       ramp slope
Pd[a] = round(F2 / f(a))                              period in ticks (1270 at a = 0, 333 at 25, 95 at 50)
```

### 2.5 Peak factor E(n) for the LFO/CLP exponential types

`E(n)` is about `32768 * 10^(-1.8 / n)` (a fall of 36 dB over `n` cycles), computed as:

- `n = 0..4`: `E(0) = 1`, and `E(n) = round(32768 * 10^(-1.8 / n))` for `n = 1..4` (519, 4125, 8231, 11627).
- `n >= 5`: `x = trunc(-135812 / n)` (16-bit; -135812 is `-4.1447 * 32768`). With `x2 = qmul(x, x)`, `x3 = qmul(x, x2)`, `x4 = qmul(x2, x2)`, `x5 = qmul(x2, x3)`, `x6 = qmul(x, x5)`, `x7 = qmul(x, x6)`:

```
E(n) = sat16(rnd( 2^31 + x*2^16 + P(x2, 16384) + P(x3, 5461) + P(x4, 1365) + P(x5, 273) + P(x, x6) + P(x, x7) ))
```

This is the Taylor series of `exp(x/32768)` with 1/6, 1/24, 1/120 as 5461, 1365, 273, except that the last two terms are taken at full weight (`x^7` and `x^8` instead of `x^6/720` and `x^7/5040`). That slip is part of the original's sound for small `n` and is kept.

## 3. Weights for Dec Lo

The weights are computed at each trigger from the attack target `target` of section 5, step 4 (Q15). On a hit into a channel whose envelope is below the velocity, or during a running attack, the target is the velocity `v`; on a softer re-hit into a sounding envelope it is `m + v/4`, so the re-hit uses the weights of that higher level.

```
Dec Lo OFF:  wD = 32767, wL = 0
otherwise:   t  = max(0, target - 8192)
             t  = sat16(rnd( 2 * P(t, 21845) ))         (t * 4/3, the doubling before the rounding)
             wD = qsq(t)
             wL = 32767 - wD
```

`wD` is the weight of Decay and `wL` the weight of Dec Lo. At `v <= 0.25` Dec Lo replaces Decay completely; MIDI velocity 127 (`v = 32512`) still gives `wD = 32088`, about 2 % Dec Lo. Stored Dec Lo values: 0 = OFF, `n = 1..51` means display value `n - 1` and table index `n - 1`. When Dec Lo is switched OFF, the last Dec Lo table values stay in the parameter block but get weight 0.

The crossfade is applied to the table values, not to the curves, with these two operations (16-bit values `a`, `b`; 32-bit values `A`, `B`):

```
xf16(a, b) = sat16(rnd( P(wD, a) + P(wL, b) ))
xf32(A, B) = floor(wD * lo(A) / 2^15) + 2 * wD * hi(A) + floor(wL * lo(B) / 2^15) + 2 * wL * hi(B)
```

In `xf32`, `lo` is the unsigned low half and `hi` the signed high half; the sum is kept as a 32-bit word whose high half saturates to 16 bits.

## 4. Parameter block

When a hit-shaping parameter changes, the channel's parameter block is rebuilt. Each entry has a Decay value and a Dec Lo value (subscripts D and L); `d` = Decay, `l` = Dec Lo index. All entries not listed are 0.

Atk Mode **Ad**:

| Entry | E | L | G |
|---|---|---|---|
| rise slope `S` | `-AS[a]` | `-AS[a]` | `-AS[a]` |
| exp index `X_D, X_L` | `XI[d], XI[l]` | 0 | 0 |
| linear slope `L_D, L_L` | 0 | `LS[d] >> 1, LS[l] >> 1` | 0 |
| hold `H_D, H_L` | -1, -1 | -1, -1 | `GS[d], GS[l]` |

Atk Mode **LFO1..3, CLP1..9** (`r = r[a]`, `Pd = Pd[a]`, `Td = DL[d]`, `Tl = DL[l]`, `/` = signed division truncating toward 0):

| Entry | LFO1 | LFO2 | LFO3 | CLP1..9 |
|---|---|---|---|---|
| rise slope `S` | `-2^29` | `-r` | `-2r` | `-2^29` |
| linear slope `L_D, L_L` | `r, r` | `2^26, 2^26` | `2r, 2r` | `r, r` |
| tail coefficient `Kt` | 0 | 0 | 0 | 198, 119, 81, 59, 44, 34, 26, 20, 16 |
| tail slope `Ct` | `r` | `2^26` | `2r` | 0 |
| hold `H_D, H_L` | -1, -1 | -1, -1 | -1, -1 | -1, -1 |

plus, by decay type (`N_D` from `Td`, `N_L` the same with `Tl`):

| Type | cycles `Y_D` | peak-factor count `Q_D` | peak step `B_D` |
|---|---|---|---|
| E, LFO | 32767 | `max(1, Td / Pd)` | 0 |
| E, CLP | `Td / Pd` | `max(1, 3 * Td / Pd)` | 0 |
| L, LFO | 32767 | 0 | `min(32767, 32767 * Pd / Td)` |
| L, CLP | `Td / Pd` | 0 | `min(32767, 32767 * Pd / Td) / 2` |
| G | `Td / Pd` | 0 | 0 |

## 5. Trigger

On every trigger (a note start or an echo repeat, `voice.md` and `echo.md`):

1. An **echo repeat** while `thr != 0` (an attack running, which in LFO/CLP modes includes every rise) is ignored by the envelope. The other parts of the voice still trigger.
2. Renormalise down (section 9).
3. `peak = v` if `v > peak`, else `peak + (v >> 2)`; a sum above 32767 gives 32767.
4. If `thr == 0`: `target = v` if `v > m`, else `m + (v >> 2)` with the same clip. Otherwise `target = v`. Set `thr = target`.
5. Compute the weights (section 3, from `target`) and the per-note values:

```
lin    = xf32(L_D, L_L)
hold   = xf16(H_D, H_L)
kd     = (X_D == 0) ? 0 : K[ xf16(X_D, X_L) >> 5 ]       the index read as unsigned 16-bit
bstep  = xf16(B_D, B_L)
ncyc   = xf16(Y_D, Y_L)
pfac   = (Q_D == 0) ? 32768 : E( xf16(Q_D, Q_L) ) + 1   used as a positive factor in Q15
```

6. `w = target - m` (16-bit), `w = 1` if it is 0. `c = mul32(w, S)`, `k = 0`, `cycles = ncyc`, `gate = -1`.

with `mul32(w, A) = floor(w * A / 2^15)` for a signed 16-bit `w` and a 32-bit `A`, kept as a 32-bit word whose high half saturates to 16 bits.

The envelope always starts from its current value; it is never reset to 0. With the Ad rise slope the attack takes `tau_a(a)` ticks whatever the distance.

## 6. Ticks and segment ends

### 6.1 Every tick (Fs/2)

```
dV = (k * u16(m) + c) mod 2^32           u16(m): the mantissa read as unsigned
V  = (V - dV) mod 2^32
w  = m >> sh                             signed shift of the new mantissa (sh = 16: 0, or -1 for m < 0)
if dV >= 0 (as signed 32-bit):  segment end if thr > w        (falling)
else:                           segment end if u16(w) > u16(thr)   (rising, unsigned compare)
```

So `k` gives an exponential fall of `k / 65536` per tick and `c` a linear step of `c / 2^16` Q15 units per tick (negative `c` rises).

### 6.2 Segment end

```
w0 = thr ;  m = thr (fraction kept) ;  run the noise coefficient update
thr = 0 ;  k = kd ;  c = mul32(w0, lin)
if w0 != 0:                                       end of a rise
    gate = hold
    if LFO/CLP mode and cycles <= 0:  k = Kt ;  c = Ct          last cycle: tail
    stop
gate = -1                                         a fall reached 0
if cycles == 0: stop                              (also the end of every Ad decay)
renormalise down (section 9)
p = floor( (pfac * peak - bstep * target) / 32768 ), at least 0, at most 32767
if p == 0: cycles = 0
thr = p ;  peak = p ;  c = mul32(p, S) ;  k = 0   start the next rise
cycles = cycles - 1 ;  if cycles == 0: peak = 0
```

### 6.3 Gate (Fs/32)

`gate > 0`: `gate - 1`. `gate == 0`: `k = 4096`, the low half of `c` is set to 0, `gate = -1`.

## 7. Resulting shapes (Atk Mode Ad)

- **Attack**: a straight line to the target; it ends on the first tick that reaches or passes the target and the value is then set exactly to it.
- **E**: `m <- m - m * kd / 65536` per tick with `kd = K[X >> 5]`, `X` the crossfaded exponential index. -36 dB comes after about `151 * X/32` ticks; measured -36 dB times: 4.1 ms (d = 0), 71 ms (10), 0.49 s (25), 2.85 s (40), 7.13 s (50). -60 dB comes at 1.667 times the -36 dB time. Renormalisation keeps the fall going far below the mantissa LSB.
- **L**: a straight line from the peak `p` to 0 in about `tau(d)` ticks (`p * LS / 2^32` per tick, crossfaded). At 0 it stops.
- **G**: holds at `p` for the crossfaded `GS` steps of the Fs/32 group (0.84 ms each), counted from the end of the attack. Then `k = 4096`: an exponential release of 1/16 per tick (time constant 0.81 ms, -60 dB after about 5.6 ms).

There is no note-off. MIDI note-off is ignored; "gate" only refers to the G decay type.

## 8. LFO1..3 and CLP1..9 (resulting shapes)

The Attack knob is a Rate and selects `Pd[a]` (15.0 Hz to 200 Hz). Each cycle is a rise from 0 to the cycle peak and a fall back to 0 (section 6.2); the next cycle starts when the fall reaches 0.

| Mode | Rise | Fall | Cycle length |
|---|---|---|---|
| LFO1 (saw down) | 4 ticks (slope `2^29`) | linear in `Pd` | about `Pd + 6` ticks |
| LFO2 (saw up) | linear in `Pd` | 32 ticks (slope `2^26`) | about `Pd + 34` ticks |
| LFO3 (triangle) | linear in `Pd/2` | linear in `Pd/2` | about `Pd + 2` ticks |
| CLP1..9 | 4 ticks | linear in `Pd` | about `Pd + 6` ticks |

The extra ticks come from the segment-end test. Peak per cycle: LFO-E multiplies by `E(n)/32768` with `n = Td/Pd` (so -36 dB after the crossfaded decay time) and cycles until the peak rounds to 0; LFO-L drops by a fixed `bstep * target / 32768` per cycle; LFO-G and CLP-G keep a constant peak for `Td/Pd + 1` cycles; CLP-E uses `n = 3 Td/Pd` (about -12 dB over the burst); CLP-L uses half the LFO step (about -6 dB). In CLP modes the fall of the last cycle uses the tail coefficient `Kt`: an exponential tail of time constant 17.4, 28.9, 42.5, 58.3, 78.2, 101, 132, 172, 215 ms for CLP1..9, independent of velocity, Decay and Dec Lo.

Worked example (Rate 25, Decay 20): `Pd = 333` ticks (17.5 ms), `Td = 5266`, `n = 15`, so 16 peaks. LFO-E peaks fall by 0.759 per cycle; CLP-E peaks by 0.912 per cycle.

## 9. Renormalisation

- **Up** (Fs/256 group, `n ≡ 128 (mod 256)`): if `thr == 0` and `m < 16384` and `sh < 16`: `sh = sh + 1`; `c = 2c` (high half saturating); `m = 2m` (16-bit shift of the high half only, the low half of `V` is not shifted); the noise filter states `lp`, `d1`, `d2`, `bp` of both sections are doubled (saturating). `hp` is not touched; it is recomputed every frame.
- **Down** (at every trigger, and at a segment end that starts a new cycle): `c = c >> sh` (arithmetic, high half saturating); `m = sat16(rnd(m * 2^16 >> sh))`; the same four filter states per section become `sat16(rnd(s * 2^16 >> sh))`; `sh = 0`.

## 10. Choke release (mute group)

When a channel is choked by another member of its mute group (`voice.md`), its noise envelope words are set to `c = 2^23` (a linear step of 1/256 of the mantissa scale per tick), `k = 1024` (1/64 per tick), `gate = 0`, `thr = 0`, and the per-note values to `ncyc = 0`, `pfac = 0`, `bstep = 32767`. The noise filter states `lp`, `d1`, `d2`, `bp` of both sections are cleared. The exponent `sh` is left as it is.

The release therefore runs at `m <- m - m/64 - 128` per tick until the channel's next Fs/32 task, where the gate (section 6.3) switches `k` to 4096: from then on `m <- m - m/16 - 128`. When `m` crosses 0 the segment end stops the envelope (`cycles` ends at 0). From full level the fade takes 2.3 to 2.8 ms, depending on where the choke falls relative to the Fs/32 task. (An earlier note gave 5.4 ms; that ignored the switch to 1/16.)

A new trigger on the choked channel starts normally from the current value.

## 11. Live edits

In normal mode the hit-shaping parameters (Attack/Rate, Atk Mode, Decay, Decay Type, Dec Lo, Filter Env) are latched at each trigger, so turning a knob affects the next hit (`parameters.md`, column "Read").

In reference mode the original's behaviour applies: after the parameter block is rebuilt, the per-note values are recomputed with the weights of the last trigger, and:

- Ad mode, rise running (`thr != 0`): `c = S` (the raw rise slope, not scaled by the remaining distance).
- Ad mode, fall running: if `gate >= 0`, `gate = hold` (the hold restarts); `k = kd`; `c = mul32(target, lin) << sh` (scaled up to the current exponent, saturating).
- LFO/CLP modes: if `ncyc >= 0`, `cycles = ncyc` (the cycle counter is reloaded). The current segment's `k` and `c` are kept.

Switching Dec Lo to OFF is the exception: it only sets the Dec Lo weight to 0 for the next trigger. The block is not rebuilt and none of the reloads above happen. Every other value of any of these parameters, Dec Lo 1..51 included, rebuilds the block and runs the reloads, also on an idle channel (with `m = 0` they have no audible effect).

## 12. Behaviours to keep

- Retriggering never restarts the attack from 0. A fast retrigger at lower velocity adds `v/4` to the current level, clipped at 1.0.
- The envelope peak equals the velocity, so noise level and filter sweep depth are linear in velocity; Dec Lo adds its crossfade on top.
- An echo repeat during a running attack does not touch the envelope.

## 13. Remaining gaps

None. The live edits of section 11 were checked against the reference emulator (December 2026), together with the rest of this file.
