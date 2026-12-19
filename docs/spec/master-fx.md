# Master effects

Four effects on the main output that the original instrument does not have (decision 23): Compressor, Drive, Crunch and Transients. The idea for the four controls comes from the Drum Buss device in Ableton Live; the processing below is our own design, written from Ableton's public descriptions of what the controls do (section 7). Code: `src/core/MasterFx.{h,cpp}`. Tests: `tests/test_masterfx.cpp` and the "master effects" section of `syd-plugin-check`.

Unlike the rest of this folder, nothing here describes the original. The engine stays as it is; these effects sit after it.

## 1. Where they sit

```
engine (38,085.9375 Hz) -> resampler -> host rate
    MAIN:     Compressor -> Drive -> Crunch -> Transients -> main output
    OUT 1..6: straight to their outputs
```

- They work on the main stereo output only. A channel sent to OUT 1..6 (decision 17) skips them. Syd Drums Single has only the main output.
- They run after the resampler, at the host rate, in 32-bit float. The engine and its bit-exact output are not touched.
- Master Level is applied in the engine, so it sits before the effects. Turning it down makes Compressor and Drive work less hard, like the input trim of a drum bus processor.
- The preview of the preset browser goes through them, so a previewed kit sounds as it would when loaded.
- With all four controls off, the main output is passed through untouched, bit for bit. Factory kits and projects made before version 0.10.0 sound exactly as before.

## 2. Controls

| Num. ID | String ID | Host name | Label | Range | Display | Default |
|---|---|---|---|---|---|---|
| 6 | `master_compressor` | Master Compressor | COMPRESSOR | 0..100 | OFF, 1% .. 100% | 0 (OFF) |
| 7 | `master_drive` | Master Drive | DRIVE | 0..100 | OFF, 1% .. 100% | 0 (OFF) |
| 8 | `master_crunch` | Master Crunch | CRUNCH | 0..100 | OFF, 1% .. 100% | 0 (OFF) |
| 9 | `master_transients` | Master Transients | TRANSIENTS | 0..200 | -100% .. OFF .. +100% | 100 (OFF) |

They are global host parameters with version hint 2, listed after channel 6 (parameters.md 5.3). They are automatable and part of the plugin state and of undo. Since 0.11.0 (decision 24) every kit stores them, and so does a USER sound of Syd Drums Single. Whether a load uses them depends on KEEP MASTER FX, a switch under the four knobs: on (the default, and in every state from before 0.11.0) a kit or sound load leaves them as they are, like Master Level and Echo Sync; off, they come from the kit or sound, and a kit or sound stored without them (the built-in banks, USER kits from 0.10.0) sets all four to OFF. A restored plugin state never takes them from a kit: they are host parameters of the state itself. Typing a Transients value takes the number as shown (`-30` is 70).

In the processing below an amount `a` is the value divided by 100 (Transients: `t = (value - 100) / 100`, so -1 .. +1).

## 3. Processing

Levels are in dB relative to full scale (1.0). All four stages are linked in stereo: one gain for both sides, worked out from the louder side.

### 3.1 Compressor

Feed-forward, peak detection, soft knee, gain worked out in dB.

- Threshold `T = -6 - 18a` dB (-6 to -24 dB), ratio `R = 1 + 3a` (1:1 to 4:1), knee 8 dB.
- Static curve: with `over = level - T`, the gain is 0 below the knee, `-(1 - 1/R) * (over + 4)^2 / 16` inside it (`|over| <= 4`) and `-(1 - 1/R) * over` above it.
- Attack 0.2 ms, release 100 ms, as one-pole smoothing of the gain in dB (attack while the reduction grows).
- Makeup gain: 85 % of the static reduction a signal at -6 dB gets. A hit that peaks around -6 dB keeps about its peak; everything under it comes up. So the drums sound denser and louder, and quiet kits get louder peaks.

### 3.2 Drive

Soft waveshaping, oversampled (section 5).

- Input gain `G = 20a` dB (up to +20 dB), into `tanh(G x + b) - tanh(b)` with an offset `b = 0.15a`. The offset makes the curve a little asymmetric, which adds even harmonics.
- The output is scaled so that a signal at 0.35 (-9 dB) keeps its level. Quiet parts and tails come up, loud peaks are rounded off.
- The shaper fades in over the first 20 % of the knob: `y = x + min(1, 5a) * (shaped - x)`.
- A DC blocker (5 Hz, first order) removes the offset the asymmetry leaves. It fades in with the shaper, so with Drive off nothing is filtered.

### 3.3 Crunch

A sine shaper on the band above 600 Hz, oversampled.

- Band: 2nd-order Butterworth high-pass at 600 Hz.
- Shaped band: `sin(K * band) * K^-0.6` with `K = 1 + 15a`. Small signals get louder (by up to 9.6 dB at full Crunch), loud ones fold over, which gives the grit on snares, claps and hats.
- What Crunch changes, `a * (shaped - band)`, goes through a one-pole low-pass at 12 kHz and is added to the input. A 100 Hz tone comes through within 1 dB and without harmonics worth hearing.

### 3.4 Transients

An attack and sustain shaper on the band above 100 Hz.

- Detection: the louder side of a 2nd-order high-pass at 100 Hz drives three envelope followers: fast (attack 0.5 ms, release 30 ms); slow attack (follows the fast envelope with a 20 ms attack and meets it at once on the way down); slow release (attack 0.5 ms, release 400 ms).
- Attack measure `A` = fast / slow attack, in dB (only during the first tens of milliseconds of a hit). Sustain measure `S` = slow release / fast, in dB (grows in the tail of a hit).
- Amounts: for `t >= 0` attack `t` and sustain `t`; for `t < 0` attack `0.3|t|` and sustain `t`. Following Ableton's description, positive values raise attack and sustain; negative values also raise the attack a little but lower the sustain.
- Gain in dB: `min(6, 0.3 * attack * A) + w * clamp(0.8 * sustain * S, -15, +8)`, at most +8 dB, where `w = clamp(1 - A / 6, 0, 1)` keeps the sustain part out of the next hit's attack. Below -66 dB the gain stays at 0 dB and it reaches its full size at -54 dB, so noise in the quiet parts is not raised. The gain is smoothed with 1 ms.
- The gain goes on a first-order split at 100 Hz: `x + (g - 1) * HP1(x)`. The two bands of a first-order split are a quarter turn apart at every frequency, so raising the upper band always adds level (no cancellation around the split), and with `g = 1` the output equals the input.

## 4. Smoothing, fade and bypass

- Each amount is smoothed per sample (time constant 15 ms) and snaps to its target when it is within 0.0001.
- When any control is on, the processed signal fades in over 20 ms (`out = dry + w * (wet - dry)`). When the last one is turned off it fades out over 20 ms; then the effects are bypassed and all their filters and envelopes are cleared.
- Settings take effect at the first sample of the host block they arrive in, like every other parameter (effects-and-output.md 9). The output depends only on the sample position and the settings, not on the host block size.
- No memory is allocated after `prepare`.

## 5. Oversampling

Drive and Crunch run oversampled: 4x up to a host rate of 50 kHz, 2x up to 100 kHz, 1x above. The stages are 2x polyphase IIR half-band filters (two chains of first-order allpass sections, elliptic design as in the classic polyphase IIR method). The first stage has 10 coefficients with a transition band of 0.04 (flat within 0.05 dB up to 0.44 of the host rate; images more than 90 dB down for content up to 0.3 of the host rate and more than 60 dB down at 0.45); the second stage has 4 coefficients with a transition band of 0.13. The filters add a phase delay of a few samples at the host rate; it is not reported to the host.

## 6. Meters

While the effects are active, the main meter and the clip light in the status strip read the main output after the effects. With the effects off they read the engine output, as before.

## 7. Sources, and what differs from Drum Buss

What Ableton publishes about Drum Buss, used as the brief:

- Ableton Live manual, Audio Effect Reference, "Drum Buss": Comp is "a fixed compressor ... before it is processed by the distortion ... fast attack, medium release and moderate ratio settings, as well as ample makeup gain"; the distortion types are waveshaping (Soft), limiting (Medium) and clipping (Hard); "Crunch adjusts the amount of sine-shaped distortion applied to mid-high frequencies"; "The Transients knob emphasizes or de-emphasizes the transients of frequencies above 100 Hz. Positive values add attack and increase sustain ... Negative values also add attack, but decrease sustain." https://www.ableton.com/en/manual/live-audio-effect-reference/
- Cycling '74, Max reference for `abl.device.drumbuss~` (ranges: drive and crunch 0 to 1, transients -1 to 1). https://docs.cycling74.com/reference/abl.device.drumbuss~
- MusicRadar, "Ableton Live 10's new Drum Buss device deconstructed" (signal flow: compressor, drive, then a split with Crunch on the mid band, then Transients). https://www.musicradar.com/how-to/ableton-live-10s-new-drum-buss-device-deconstructed
- Ableton blog, "The Making of Live's New Effects" (2018), on how the device came about. https://www.ableton.com/en/blog/live-10s-new-effects-look-behind-scenes/

No numbers for the compressor, the crunch band or the transient detector are published; the values in section 3 were set by measuring renders of factory kits (peak, RMS and four frequency bands per setting, and attack and tail levels of single hits).

Differences:

- Compressor is a knob (amount) where Drum Buss has an on/off switch.
- Drive has one character (soft waveshaping); there is no Medium or Hard type.
- There are no Trim, Damp, Boom, Output or Dry/Wet controls. Master Level does the job of Trim. The 12 kHz smoothing inside Crunch stands in for a fixed Damp.
