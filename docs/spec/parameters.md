# Parameter inventory

The complete list of parameters: per channel, global, and the state that is not a host parameter. This list is the input for the interface design (decision 5) and for the plugin's host parameters (PLAN, phase 4). Behaviour behind each parameter is in the other spec files; this file says what the parameter is, how it is shown, how it is stored and how the host sees it.

## 1. Summary

- **34 stored parameters per channel**, the same fields as one channel record of a `.nd2p` program (section 7). (Earlier notes say 35. The original's own parameter definition has 37 entries in record order, three of them unused gaps, so 34 is right.)
- **2 more host parameters per channel** from the decisions: Mute and Solo (channel strip, decision 15).
- **1 stored field is not a channel host parameter**: Echo BPM. The original plays every echo at channel 1's tempo, so Syd Drums has one global echo tempo instead (decision 17).
- **5 per-channel settings that are state, not host parameters**: MIDI Note, Velocity Curve, Chromatic, Chromatic MIDI Channel (decision 4) and Output (decision 17).
- **5 global host parameters**: Master Level, Independent Noise, Echo Sync, Echo Tempo, Echo Division. Global state: MIDI Channel.
- Host parameter count: 6 x 35 + 5 = 215 in version 0.9, plus the four master effects of version 0.10.0 (section 5.1, `master-fx.md`): **219**. Syd Drums Single: 35 - 2 + 4 + 4 = **41** (no Mute, Solo or Independent Noise). JUCE adds a Bypass parameter for the host on top.

## 2. Column meanings

| Column | Meaning |
|---|---|
| Slot | Fixed number within the channel block. Numeric ID = `1000 * channel + slot` (section 5) |
| Label | Interface label, capitals, for the DIN label font (decision 9) |
| Full name | Used in the host as `<channel> <full name>`, for example `1 Tone Pitch`, and in the read-out and tooltips |
| Stored | Integer range of the stored value, step 1. Host parameters are integer or list parameters over exactly this range |
| Display | How the value is shown (formulas in section 4) |
| Default | Reset value (double-click, decision 14) and the INIT value |
| Bits | Bit offset and width in the 28-byte channel record of a `.nd2p` file (section 7.3) |
| CC | MIDI CC number from the original's manual (for reference; see section 7.5) |
| Read | **hit**: latched when the channel is triggered (note or echo repeat), so automation acts on the next hit. **live**: acts on a sounding note at the update rate of its block. **event**: read when the echo or the mute group uses it. **smooth**: gain target of the level smoother |
| Auto | Automatable by the host |

## 3. Channel parameters

Group order follows the signal flow of decision 15: TONE, MIX, NOISE, CLICK, DIST, EQ, ECHO, OUTPUT, MIDI.

### 3.1 TONE

The behaviour and the time and label formulas of these parameters are defined in the tone files (`tone-common.md` and the model files). Labels of Spectra and Timbre follow the selected wave (decision 15).

| Slot | Label | Full name | Stored | Display | Default | Bits | CC | Read | Auto |
|---|---|---|---|---|---|---|---|---|---|
| 0 | WAVE | Tone Wave | 0..39 (list) | code and name, for example "A3 SAW" (D1) | d1 | 102 / 6 | 46 | hit | yes |
| 1 | SPECTRA | Tone Spectra | 0..99 | number; label per wave | 50 | 108 / 7 | 30 | live | yes |
| 2 | TIMBRE | Tone Timbre | 0..50 | number; label per wave; greyed out on A1 | 0 | 121 / 6 | 52 | live | yes |
| 3 | TIMBRE ENV | Tone Timbre Env | 0..50 | number | 25 | 115 / 6 | 53 | hit | yes |
| 4 | TIMBRE DECAY | Tone Timbre Decay | 0..50 | time (tone-common.md) | 25 | 127 / 6 | 47 | hit | yes |
| 5 | PUNCH | Tone Punch | 0..5 (list) | OFF, L1, L2, L3, UP, DOWN | OFF | 136 / 3 | 48 | hit | yes |
| 6 | DECAY | Tone Decay | 0..50 | time (tone-common.md) | 25 | 141 / 6 | 50 | hit | yes |
| 7 | DECAY TYPE | Tone Decay Type | 0..1 (list) | EXP, LIN | EXP | 139 / 2 | 49 | hit | yes |
| 8 | DEC LO | Tone Dec Lo | 0..51 | OFF, then 0..50 as a time (D6) | OFF | 147 / 6 | 51 | hit | yes |
| 9 | PITCH | Tone Pitch | 0..255 | note and Hz, half-semitone steps (D2) | 120 (C3, 261.6 Hz) | 153 / 8 | 31 / 63 | hit | yes |
| 10 | BEND | Tone Bend | 0..100 | -50..+50 (stored - 50) | 50 (0) | 161 / 7 | 54 | hit | yes |
| 11 | BEND TIME | Tone Bend Time | 0..50 | time (tone-common.md) | 25 | 168 / 6 | 55 | hit | yes |

Slots 12..19 are spare.

### 3.2 MIX

| Slot | Label | Full name | Stored | Display | Default | Bits | CC | Read | Auto |
|---|---|---|---|---|---|---|---|---|---|
| 20 | MIX | Mix | 0..40 | "T 20 / N 12" (D3); 0 = noise only, 40 = tone only | 20 | 186 / 6 | 58 | live | yes |

Slots 21..29 are spare.

### 3.3 NOISE

| Slot | Label | Full name | Stored | Display | Default | Bits | CC | Read | Auto |
|---|---|---|---|---|---|---|---|---|---|
| 30 | FILTER | Noise Filter Type | 0..6 (list) | LP12, LP24, BP6, BP12, HP12, HP24, HPHC | LP12 | 2 / 3 | 15 | live | yes |
| 31 | FREQ | Noise Filter Freq | 0..50 | Hz for the current type (D4) | 25 | 5 / 6 | 14 | live | yes |
| 32 | RES | Noise Filter Res | 0..20 | number and Q (D5) | 0 | 11 / 5 | 17 | live | yes |
| 33 | FILTER ENV | Noise Filter Env | 0..100 | -50..+50 (stored - 50) | 50 (0) | 193 / 7 | 16 | hit | yes |
| 34 | MODE | Noise Env Mode | 0..12 (list) | AD, LFO1, LFO2, LFO3, CLP1..CLP9 | AD | 30 / 4 | 19 | hit | yes |
| 35 | ATTACK (RATE) | Noise Attack | 0..50 | AD: time; LFO and CLP: Hz, and the label reads RATE (D6) | 0 | 22 / 6 | 18 | hit | yes |
| 36 | DECAY | Noise Decay | 0..50 | time (D6) | 25 (0.50 s) | 36 / 6 | 21 | hit | yes |
| 37 | DECAY TYPE | Noise Decay Type | 0..2 (list) | EXP, LIN, GATE | EXP | 34 / 2 | 20 | hit | yes |
| 38 | DEC LO | Noise Dec Lo | 0..51 | OFF, then 0..50 as a time (D6) | OFF | 42 / 6 | 22 | hit | yes |

Slots 39..49 are spare.

### 3.4 CLICK

| Slot | Label | Full name | Stored | Display | Default | Bits | CC | Read | Auto |
|---|---|---|---|---|---|---|---|---|---|
| 50 | LEVEL | Click Level | 0..50 | number, 0 shown as OFF | 0 | 174 / 6 | 56 | hit | yes |
| 51 | TYPE | Click Type | 0..35 (list) | N1..N9, P1..P9, PH1..PH9, C1..C9 (D7) | N1 | 180 / 6 | 57 | hit | yes |

### 3.5 DIST

| Slot | Label | Full name | Stored | Display | Default | Bits | CC | Read | Auto |
|---|---|---|---|---|---|---|---|---|---|
| 60 | AMOUNT | Dist Amount | 0..50 | 0 = OFF; S&H and RING also show their rate in Hz (D8) | 0 | 48 / 6 | 23 | live | yes |
| 61 | TYPE | Dist Type | 0..2 (list) | DRIVE, S&H, RING | DRIVE | 57 / 2 | 24 | live | yes |

### 3.6 EQ

| Slot | Label | Full name | Stored | Display | Default | Bits | CC | Read | Auto |
|---|---|---|---|---|---|---|---|---|---|
| 70 | FREQ | EQ Freq | 0..50 | Hz, the real centre frequency (D9) | 25 (1.36 kHz) | 65 / 6 | 25 | live | yes |
| 71 | GAIN | EQ Gain | 0..48 | -24..+24 dB (stored - 24) | 24 (0 dB) | 59 / 6 | 26 | live | yes |

### 3.7 ECHO

| Slot | Label | Full name | Stored | Display | Default | Bits | CC | Read | Auto |
|---|---|---|---|---|---|---|---|---|---|
| 80 | FEEDBACK | Echo Feedback | 0..29 | 0..20, then REP 1..REP 9 | 0 | 81 / 5 | 27 | event | yes |
| 81 | AMOUNT | Echo Amount | 0..20 | number, 0 shown as OFF | 0 | 86 / 5 | 28 | event | yes |

Slot 82 (`echo_bpm`) is retired and never reused. The record field still exists in `.nd2p` files; on import channel 1's value becomes the global Echo Tempo (section 5.1, `echo.md` 2).

### 3.8 OUTPUT

| Slot | Label | Full name | Stored | Display | Default | Bits | CC | Read | Auto |
|---|---|---|---|---|---|---|---|---|---|
| 90 | LEVEL | Level | 0..50 | number and dB (D11) | 50 | 91 / 6 | 7 | smooth | yes |
| 91 | PAN | Pan | 0..40 | L20..C..R20 (D12) | 20 (C) | 200 / 6 | 10 | smooth | yes |
| 92 | MUTE GROUP | Mute Group | 0..1 | OFF, ON | OFF | 192 / 1 | 59 | event | yes |
| 93 | MUTE | Mute | 0..1 | OFF, ON | OFF | not stored | none | smooth | yes |
| 94 | SOLO | Solo | 0..1 | OFF, ON | OFF | not stored | none | smooth | yes |

Mute and Solo belong to the channel strip (decision 15). They are saved with the plugin state, not in kit presets. When any channel is soloed, the channels without Solo are treated as muted. Mute fades the channel's output gains to 0 through the smoother (`effects-and-output.md`, section 7); the voice keeps running.

| 95 | OUTPUT | Output | 0..6 (list) | MAIN, OUT 1..OUT 6 | MAIN | not stored | none | live | no |

Output is state, not a host parameter: it is saved with the plugin state, not in kit presets, and is not automatable. A channel set to OUT n leaves the main mix and plays only on channel output n; several channels may share an output. If the host has that output bus disabled, the channel plays on MAIN (`effects-and-output.md` 8.1).

Slots 96..99 are spare.

### 3.9 MIDI (state, not host parameters)

| Slot | Label | Full name | Range | Display | Default | In kit preset |
|---|---|---|---|---|---|---|
| 100 | NOTE | MIDI Note | 0..127 | note name, Ableton octaves (36 = C1) | 35 + channel (C1..F1) | no |
| 101 | VELOCITY | Velocity Curve | 0..5 (list) | LIN, LOG 1, LOG 2, LOG 3, OFFSET 1, OFFSET 2 | LIN | yes |
| 102 | CHROMATIC | Chromatic Mode | 0..1 | OFF, ON | OFF | no |
| 103 | MIDI CH | Chromatic MIDI Channel | 1..16 | number | the channel number | no |

These are not automatable and not host parameters, which keeps the host list smaller; they are saved in the plugin state. MIDI Note and the chromatic settings belong to the user's setup and are not changed by loading a kit. The velocity curve shapes the sound and is part of a kit. Behaviour: `voice.md`.

Slots 104..999 are spare.

## 4. Display formulas

Formatting rules: times below 10 ms with one decimal ("4.1 ms"), below 1 s as whole milliseconds ("499 ms"), from 1 s with two decimals ("2.68 s"). Frequencies below 1 kHz as whole Hz ("146 Hz"), from 1 kHz with three significant digits ("1.36 kHz", "11.8 kHz"). Levels in dB with one decimal. Digits use fixed width (decision 9).

| # | Parameter | Formula |
|---|---|---|
| D1 | Tone Wave | host list order: A1, A2, A3, A4, A5, A6, r1, r2, t1, F1..F6, H1..H7, P1..P4, d1..d9, C1, C2, C3, then the two extra waves d10, d11 (decision 10). Stored code for each, in that order: 23, 26, 24, 25, 36, 37, 38, 39, 35, 28..33, 0..6, 15..18, 7..14, 27, 21, 22, 34, then 19, 20. Host index = "UI #" in `tone-common.md` section 2 minus 1. Full names ("A3 Saw"): same table |
| D2 | Tone Pitch | note = stored / 2 (MIDI note, 60.0 = C3 in Ableton naming); odd stored values are a quarter tone up and show "+50c"; Hz = `440 * 2^((stored/2 - 69) / 12)`. Example: 120 = "C3 261.6 Hz", 121 = "C3+50c 269.3 Hz". Range 8.18 Hz (C-2) to 12.9 kHz |
| D3 | Mix | tone `min(m, 20)`, noise `min(40 - m, 20)`, shown "T 20 / N 12" |
| D4 | Noise Filter Freq | `fc(i)` with `i = floor(cw / 64)` computed as in `noise.md` 5.1 with `e = 0` for the current filter type. LP12 at 0 / 25 / 50: 50 Hz / 1.94 kHz / 17.1 kHz |
| D5 | Noise Filter Res | number, and `Q = 1 / (2R)` with `R` from `noise.md` 6: Q 0.50 at 0, 4.57 at 20 |
| D6 | Noise Attack, Decay, Dec Lo | Attack in AD mode: `T_att(a)` (`envelopes.md` 2), 0.12 ms at 0 to 2.00 s at 50. Attack in LFO/CLP modes: `f_LFO(a)`, 15.0 Hz to 200 Hz. Decay: `T_dec(d)`, 2.0 ms to 8.00 s. Dec Lo: OFF, or `T_dec(stored - 1)` |
| D7 | Click Type | short N1..N9, P1..P9, PH1..PH9, C1..C9; full names "Noise 1".."Noise 9", "Pulse 1".., "Pulse HP 1".., "Chirp 1".. |
| D8 | Dist Amount | number; for S&H also the hold rate `Fs * R(a) / 65536`; for RING the carrier `Fs * inc(a) / 65536` (`effects-and-output.md` 3) |
| D9 | EQ Freq | `f0 = 187.358977 * 1.0867358333^f - 137.953441` Hz (`effects-and-output.md` 5.2), three significant digits (49.4 Hz to 11.9 kHz). The original's panel labels differ by up to 6 %; we show the real value |
| D10 | Echo BPM | `r + 30` up to 470, `2r - 440` up to 520, `5r - 2000` up to 540, `10r - 4700` up to 570 (`echo.md` 2) |
| D11 | Level | number, plus `40 * log10(L / 50)` dB ("-6.2 dB" at 35; OFF at 0) |
| D12 | Pan | `p < 20`: "L" and `20 - p`; `p = 20`: "C"; `p > 20`: "R" and `p - 20`. 0 is hard left |

Full names for list values, for tooltips and the read-out: filter types "Low-pass 12 dB", "Low-pass 24 dB", "Band-pass 6 dB", "Band-pass 12 dB", "High-pass 12 dB", "High-pass 24 dB", "High-pass 24 dB with high cut"; modes "Attack-decay", "LFO saw down", "LFO saw up", "LFO triangle", "Clap 1".."Clap 9"; decay types "Exponential", "Linear", "Gate"; distortion "Drive", "Sample and hold", "Ring modulator"; punch "Off", "Level 1".."Level 3", "Octave up", "Octave down".

## 5. Host parameter IDs

### 5.1 Global parameters

| Num. ID | String ID | Host name | Label | Range | Display | Default | Read | Auto |
|---|---|---|---|---|---|---|---|---|
| 1 | `master_level` | Master Level | MASTER | 0..127 | number and dB, `40 * log10(M / 127)` | 127 (0 dB) | smooth | yes |
| 2 | `noise_independent` | Independent Noise | INDEPENDENT NOISE | 0..1 | OFF, ON | OFF | live | yes |
| 3 | `echo_sync` | Echo Sync | SYNC | 0..1 | OFF, ON | ON | event | yes |
| 4 | `echo_tempo` | Echo Tempo | TEMPO | 0..570 | BPM 30..1000 (D10) | 90 (120 BPM) | event | yes |
| 5 | `echo_division` | Echo Division | DIVISION | 0..10 (list) | 1/2, 1/4 D, 1/4, 1/4 T, 1/8 D, 1/8, 1/8 T, 1/16 D, 1/16, 1/16 T, 1/32 | 2 (1/4) | event | yes |
| 6 | `master_compressor` | Master Compressor | COMPRESSOR | 0..100 | OFF, 1% .. 100% | 0 (OFF) | smooth | yes |
| 7 | `master_drive` | Master Drive | DRIVE | 0..100 | OFF, 1% .. 100% | 0 (OFF) | smooth | yes |
| 8 | `master_crunch` | Master Crunch | CRUNCH | 0..100 | OFF, 1% .. 100% | 0 (OFF) | smooth | yes |
| 9 | `master_transients` | Master Transients | TRANSIENTS | 0..200 | -100% .. OFF .. +100% (stored value - 100) | 100 (OFF) | smooth | yes |

Echo Tempo is used when Sync is off, and when Sync is on but the host gives no tempo (Standalone, or a host that is stopped without a tempo). Echo Division is used only when Sync is on; 1/4 is one beat, which is what the original's BPM means. Echo Tempo is part of a kit preset; Sync and Division belong to the user's setup, like Master Level, and are not changed by loading a kit. Behaviour: `echo.md` 2.

Global state (not a host parameter): **MIDI Channel** for the note map, Omni or 1..16, default Omni (`voice.md` 2).

Numbers 6..9 are the master effects (decision 23, `master-fx.md`), added in version 0.10.0 with version hint 2. Unlike Master Level they are stored with every kit since 0.11.0, but a kit load changes them only while KEEP MASTER FX is off (decision 24, `master-fx.md`). Reserved global numbers: 10..99 for later global parameters; 100..115 for the eight internal macros and 120 for the A/B morph planned for 1.x (PLAN, "Later"). Not used in version 1.

### 5.2 Channel parameters

- **String ID** = `c<channel>_<key>`, with the key from the table below. Example: `c1_tone_pitch`. The string ID is the permanent identity of a parameter: JUCE derives the VST3 and AU parameter IDs from it, so it must never change once released. All version 1 parameters get version hint 1; parameters added later get a higher hint.
- **Numeric ID** = `1000 * channel + slot`, for example 1009 for channel 1 Tone Pitch. Used in documentation, state files, test tools and the CLAP port if one comes. It never changes either.
- **Host name** = `<channel> <full name>`, for example `1 Tone Pitch`. Never `C1 ...`, which reads as a note name in Live. The short title (VST3 `shortTitle`) is the label.
- New parameters take a spare slot in their group, so existing IDs stay put.

| Slot | Key | Slot | Key | Slot | Key |
|---|---|---|---|---|---|
| 0 | `tone_wave` | 20 | `mix` | 60 | `dist_amount` |
| 1 | `tone_spectra` | 30 | `noise_filter_type` | 61 | `dist_type` |
| 2 | `tone_timbre` | 31 | `noise_filter_freq` | 70 | `eq_freq` |
| 3 | `tone_timb_env` | 32 | `noise_filter_res` | 71 | `eq_gain` |
| 4 | `tone_timb_dec` | 33 | `noise_filter_env` | 80 | `echo_feedback` |
| 5 | `tone_punch` | 34 | `noise_atk_mode` | 81 | `echo_amount` |
| 6 | `tone_decay` | 35 | `noise_attack` | 82 | retired (`echo_bpm`) |
| 7 | `tone_decay_type` | 36 | `noise_decay` | 90 | `level` |
| 8 | `tone_dec_lo` | 37 | `noise_decay_type` | 91 | `pan` |
| 9 | `tone_pitch` | 38 | `noise_dec_lo` | 92 | `mute_group` |
| 10 | `tone_bend` | 50 | `click_level` | 93 | `mute` |
| 11 | `tone_bend_time` | 51 | `click_type` | 94 | `solo` |

The keys of the stored parameters are the same names as the record fields in section 7.3, so import code and host parameters share one vocabulary.

### 5.3 Host list order

Globals first (Master Level, Independent Noise, Echo Sync, Echo Tempo, Echo Division), then channel 1 to 6, then the master effects (Compressor, Drive, Crunch, Transients; added later, so they come last and the version 0.9 parameters keep their positions). Within each channel the order is the same:

1. The eight quick-page parameters (section 6), in quick-page order.
2. The rest of TONE: Wave, Spectra, Timbre, Timbre Env, Timbre Decay, Punch, Decay Type, Dec Lo, Bend Time.
3. NOISE: Filter Type, Res, Filter Env, Mode, Attack, Decay Type, Dec Lo.
4. CLICK Type, DIST Type, EQ Freq, EQ Gain.
5. ECHO: Feedback, Amount.
6. OUTPUT: Level, Pan, Mute Group, Mute, Solo.

The order is for the host's lists and for building the Live presets; identity comes from the IDs, never from the position.

### 5.4 Host behaviour

- List parameters (Wave, Filter Type, Mode, Decay Types, Punch, Click Type, Dist Type, Mute Group, Mute, Solo, Independent Noise, Echo Sync, Echo Division) are stepped, automatable and flagged as lists, so hosts show names and draw stepped lanes.
- Every control sends begin, change and end edit messages, so Live records automation on first touch.
- A preset load is one state change with one host refresh, not 215 separate parameter changes.

## 6. KIT tab quick page

Each channel column on the KIT tab shows eight controls (decision 15), next to Level, Pan and Mute Group which the KIT tab shows anyway:

| # | Label | Parameter | Why |
|---|---|---|---|
| 1 | PITCH | Tone Pitch | the first thing to set when building or adapting a kit |
| 2 | BEND | Tone Bend | the pitch sweep that makes a kick or a tom; set away from 0 in 60 % of the 1,200 factory channels |
| 3 | DECAY | Tone Decay | length of the body; the most automated drum parameter in techno ("decay up before the break") |
| 4 | MIX | Mix | tone against noise in one knob, the fastest way to change the character of a sound |
| 5 | NOISE FREQ | Noise Filter Freq | brightness of hats, snares and claps; the classic filter automation target |
| 6 | NOISE DECAY | Noise Decay | length of hats, snare rattle and claps |
| 7 | CLICK | Click Level | attack of the hit; used in 80 % of factory channels |
| 8 | DRIVE | Dist Amount | grit; usable on every sound |

What was left out, and why:

- **Timbre** changes meaning with the wave (filter, FM amount, oscillator mix), so its label would differ per column and its effect is hard to predict from the KIT overview. It stays on the channel tab.
- **Echo Amount** is 0 in 89 % of factory channels; echo is set up per channel, not tweaked across a kit.
- **Level and Pan** are already on the KIT tab outside the quick page, so the eight slots go to sound parameters.

The same eight lead each channel's host parameter list (section 5.3), so a Push bank or Live's Configure panel shows them first, as in Ableton's own DS drum devices, which also have about eight controls each.

## 7. Import formats

Syd Drums imports `.nd2_bank` files, `.nd2p` files and program dumps over SysEx (PLAN, phase 4). These formats belong to the original instrument; they are described here only so the import can read them.

### 7.1 `.nd2_bank`

A ZIP archive with all entries stored (no compression) and 50 entries named `Program 000.nd2p` to `Program 049.nd2p`, 201 bytes each. The program number inside each file's header decides its slot. Archives with more than 50 entries are invalid.

### 7.2 `.nd2p` (201 bytes)

| Offset | Size | Content |
|---|---|---|
| 0 | 4 | ASCII `CBIN` |
| 4 | 4 | container version, unsigned 32-bit little-endian, must be 0 |
| 8 | 4 | ASCII `nd2p` |
| 12 | 2 | bank index, unsigned 16-bit little-endian |
| 14 | 2 | program index 0..49, unsigned 16-bit little-endian |
| 16 | 4 | not initialised by the original software; ignore |
| 20 | 4 | program format version, unsigned 32-bit little-endian: 3 in the factory banks, 2 or 4 in some artist banks. Versions 2, 3 and 4 have the same layout and are accepted without a warning; other values load with a warning |
| 24 | 175 | program payload |
| 199 | 2 | CRC-16 (7.4), little-endian, over bytes 0..198 |

Payload (175 bytes, offsets relative to the payload):

| Offset | Size | Content |
|---|---|---|
| 0 | 5 | program-global area, zero in all known programs; ignore |
| 5 + 28 k | 28 | channel record `k = 0..5` (channels 1..6) |
| 173 | 2 | CRC-16, little-endian, over payload bytes 0..172 |

So channel `k` starts at file offset `29 + 28 k`.

### 7.3 Channel record (28 bytes)

The record is one 224-bit stream. Bit 0 is the most significant bit of byte 0, bit 223 the least significant bit of byte 27. Each field is an unsigned integer stored most significant bit first, without byte alignment. The bit offsets and widths are in the "Bits" columns of section 3; unused bits (0..1, 16..21, 28..29, 54..56, 97..101, 133..135, 206..223) are zero.

Field keys, in record order: `noise_filter_type` (2/3), `noise_filter_freq` (5/6), `noise_filter_res` (11/5), `noise_attack` (22/6), `noise_atk_mode` (30/4), `noise_decay_type` (34/2), `noise_decay` (36/6), `noise_dec_lo` (42/6), `dist_amount` (48/6), `dist_type` (57/2), `eq_gain` (59/6), `eq_freq` (65/6), `echo_bpm` (71/10), `echo_feedback` (81/5), `echo_amount` (86/5), `level` (91/6), `tone_wave` (102/6), `tone_spectra` (108/7), `tone_timb_env` (115/6), `tone_timbre` (121/6), `tone_timb_dec` (127/6), `tone_punch` (136/3), `tone_decay_type` (139/2), `tone_decay` (141/6), `tone_dec_lo` (147/6), `tone_pitch` (153/8), `tone_bend` (161/7), `tone_bend_time` (168/6), `click_level` (174/6), `click_type` (180/6), `mix` (186/6), `mute_group` (192/1), `noise_filter_env` (193/7), `pan` (200/6).

Import rules:

- Some fields are read by the original with the unused bits in front of them included (Filter Type, Mode, Dist Type, Punch). Those bits are zero in every known program; Syd Drums reads the documented width only.
- Stored values map one to one onto the channel parameters of section 3, with two exceptions: `tone_wave` holds the wave code, which maps to the host list index through D1 (codes 19 and 20 are the two extra waves), and `echo_bpm` of channel 1 becomes the global Echo Tempo; `echo_bpm` of channels 2..6 is ignored, as on the original.
- Export to `.nd2p` writes the global Echo Tempo into `echo_bpm` of all six channels.
- Values above a parameter's range are clamped and reported (none occur in the 200 factory programs).
- Both CRCs are checked. A file with a wrong CRC is reported; the user can still choose to load it.
- Things that are not in a program: Master Level, Echo Sync and Division, MIDI settings, outputs, velocity curves (set to LIN on import), mute and solo.

### 7.4 CRC

CRC-16/CCITT-FALSE: polynomial 0x1021, initial value 0xFFFF, most significant bit first, no reflection, no final XOR. Used for the file CRC, the payload CRC and the SysEx checksum.

### 7.5 SysEx program dumps

Frame:

```
F0 33 7F 7F <protocol> <version> <message> <fields ...> <checksum> F7
```

- `33` is the manufacturer byte; anything else is rejected.
- Program dumps use protocol 8, version 3 (versions 1..3 are accepted).
- The checksum byte is the top 7 bits of the CRC-16 (7.4) computed over all bytes from `F0` up to and including the last field byte: `checksum = crc >> 9`.
- Message 8, a stored program: fields `bank | 0x40`, `program`, `format` (3), then the 175-byte payload packed into 200 bytes. Message 6 carries the edit buffer with the same packed payload; its header fields follow the same pattern (to be confirmed with a real dump).
- **7-bit packing**: the payload is read as one bit stream, most significant bit first, and cut into groups of 7 bits; group `i` becomes SysEx byte `i` (bit `j` of the stream lands in byte `j / 7` under mask `0x40 >> (j mod 7)`). 175 bytes = 1400 bits = 200 SysEx bytes.

CC numbers (section 3) are listed for reference and for a possible later option to receive the original's CC messages. The original scales a CC value to a stored value as `stored = (cc * (max + 1)) >> 7`, with `max` the parameter's top stored value; Pitch and Echo BPM use MSB/LSB pairs, sent LSB first, and CC 70 selects the channel that receives CCs on the global MIDI channel. Version 1 does not receive CCs (decision 17).

## 8. Settled questions

The open questions of the first draft were answered on 12 December 2026 (decision 17): Single channel mode is a second plugin, "Syd Drums Single"; one global echo tempo with host sync, on by default; no reception of the original's CC messages in version 1; Master defaults to 127; and a per-channel output selector.
