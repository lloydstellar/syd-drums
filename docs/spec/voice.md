# Voice start, MIDI and mute group

Each channel is one voice. This file covers how note events reach a channel, how velocity is formed, what a note start does, retrigger behaviour, and the mute group. Decisions 4 and 8 (`docs/decisions.md`) apply. Conventions are in `README.md`.

## 1. Modes

- **Kit**: one instance plays all six channels.
- **Single channel**: one instance plays one channel, for one instance per Drum Rack pad. This is a second plugin, "Syd Drums Single", built from the same code with one channel's parameters plus the echo settings and Master: 37 host parameters, under Live's limit of 64 (decision 17). It has no Independent Noise switch (one channel uses one noise stream), no Mute and Solo (the Live track has those) and no Output setting. In Single channel mode the mute group has no members to choke; choke is left to the host (Live's choke groups).

## 2. Note map

- Each channel has a **MIDI Note**. Defaults: channel 1..6 = notes 36..41 (C1..F1 in Ableton's naming, where note 60 is C3).
- A note-on with a matching note number triggers the channel. Several channels may share a note; all of them trigger.
- **Global MIDI Channel** (Omni or 1..16, default Omni) selects which MIDI channel the note map listens to.
- **Learn**: arming learn on a channel sets its MIDI Note to the next incoming note-on number, then disarms.
- **Note-off is ignored**, as in the original. A note-on with velocity 0 is a note-off and is ignored.
- MIDI program change, pitch bend and aftertouch are ignored in version 1.

### 2.1 Chromatic mode (per channel)

- **Chromatic** on/off and **Chromatic MIDI Channel** (1..16, default = the channel number 1..6).
- With Chromatic on, every note-on on that MIDI channel triggers this channel and sets the pitch offset: `pitch index = clamp(Pitch + 2 * (note - 60), 0, 255)` in half-semitone steps. So with Pitch at 60.0 (stored 120), the incoming note plays at its own pitch.
- A MIDI channel claimed by a chromatic channel is not used by the note map. If two channels claim the same MIDI channel, both trigger.
- A channel with Chromatic on leaves the note map: its MIDI Note no longer triggers it, it plays only notes on its Chromatic MIDI Channel (decision 4).
- The pitch offset is stored with each echo record, so repeats keep the pitch of the hit that caused them (`echo.md`).
- Without Chromatic the pitch offset is 0.

## 3. Velocity

### 3.1 Source

`v = vel * 256` (Q15) for a MIDI velocity `vel = 1..127`, so `vel = 127` gives 32512, not 32767. This is the original's MIDI path, which uses no curve. The UI audition (clicking a channel's hit light, decision 14) uses `vel = 80`.

### 3.2 Velocity curves (per channel)

Each channel has a **Velocity Curve**: LIN, LOG 1, LOG 2, LOG 3, OFFSET 1, OFFSET 2 (the original's d.Lin, d.L1..L3 and d.OL1..OL2). LIN is the default and is exactly the MIDI path above (no change). The other five are the original's pad curves: LOG 1..3 compress the dynamics (soft hits louder), OFFSET 1..2 add a fixed level with little dynamics left.

A curve is a table `T[0..32]` of 33 Q15 points:

```
T[i] = min(32767, round(32768 * g(min(i, 31) / 31)))        i = 0..32

LOG 1     g(x) = ln(1 + 5x) / ln 6
LOG 2     g(x) = ln(1 + 40x) / ln 41
LOG 3     g(x) = ln(1 + 450x) / ln 451
OFFSET 1  g(x) = 0.3 + 0.7x
OFFSET 2  g(x) = 0.6 + 0.4x
```

Computed in double precision this reproduces the original's five tables exactly. Point 32 repeats point 31 (32767), so every curve reaches full scale at `v = 31 * 1024 = 31744` and stays there. The curve is applied to `v` by linear interpolation, as the original does for its pads:

```
i  = v >> 10                                   0..31
f  = (v & 1023) << 6                           unsigned 16-bit fraction
v' = T[i] + floor((T[i+1] - T[i]) * f / 65536)
```

Between the points the interpolation differs from the formula `g` (by up to 751 LSB for LOG 2 and 4587 LSB for LOG 3 at low velocity); use the table, not `g(v)`. The original only uses these curves on its pads, never on MIDI; applying them to MIDI is our choice (decision 4).

### 3.3 Where velocity goes

| Term | Used by |
|---|---|
| `v` | noise envelope target and running peak (`envelopes.md`), echo record velocity (`echo.md`), mute group threshold, bend envelope start, Dec Lo weight |
| `v / 2` | amplitude of the sine-family tone models (`tone-common.md`) |
| `v^2` (`qsq(v)`) | click excitation (`click.md`) |
| `v^4` | pitch punch PUP/Pdn (`tone-common.md`) |
| `w = (max(0, x - 0.25) / 0.75)^2` | Dec Lo crossfade. For the noise envelope `x` is the attack target, which is `v` except on a softer re-hit into a sounding envelope (`envelopes.md` 3); for the tone see `tone-common.md` |

## 4. Timing of note starts (decision 8)

- A note event at host sample position `h` is converted to engine time `t = h * Fs / F_host` (exact rational arithmetic, `effects-and-output.md`, "Resampling"). The voice starts at the frame boundary just before engine frame `ceil(t)`: after that boundary's task group, before the frame is rendered.
- At the start, the channel's frame counter is moved to `n ≡ 8 (mod 16)` and the Fs/16 group runs first (`README.md`, per-channel counters). This keeps every hit's internal timing identical to the original.
- Notes that arrive at the same position all start at the same boundary, in the order received. Two starts of the same channel at one boundary are applied one after the other; the second sees the state left by the first.
- There is no limit on events per second.

In reference mode: starts wait for the next boundary where the counter becomes `n ≡ 8 (mod 16)`, and incoming events are serialised to one per 1/1250 s.

## 5. What a note start does

For a trigger of channel `c` with MIDI velocity `vel` (from MIDI or audition):

1. `v = curve_c(vel * 256)` (section 3).
2. **Mute group choke** (section 7), only for MIDI hits and auditions with `vel >= 17`, never for echo repeats.
3. **Echo record** for this hit: append to the echo queue (`echo.md`). Not done for echo repeats.
4. **Latch** the channel's hit-shaping parameters (`parameters.md`, column "Read" = hit). Echo repeats latch too, so automation between repeats affects later repeats.
5. **Noise envelope** trigger (`envelopes.md`, section 5). An echo repeat during a running attack skips this step.
6. **Click** trigger (`click.md`, section 4).
7. **Tone** start with the pitch offset (`tone-common.md`).

An echo repeat runs steps 4 to 7 with its own velocity and stored pitch offset.

## 6. Retrigger

Retriggering a sounding channel never fades or resets it:

- envelopes restart from their current value; when the new hit is softer than the current peak the new peak is `old + v/4` (capped at 1.0), otherwise `v`;
- the sine-based tone models keep their waveform continuous (`tone-common.md`);
- click excitations add up (capped) and the click filter state is kept;
- the noise filter state is kept.

## 7. Mute group and choke

- Each channel has a **Mute Group** flag. A kit has one mute group: the set of channels with the flag on.
- Choke happens on MIDI hits and auditions with `vel >= 17` (MIDI velocity, before the curve). Echo repeats never choke.
- **Group of two or more members**: a hit on a member makes every other member:
  - release its noise envelope fast (`envelopes.md`, section 10, 2.3 to 2.8 ms from full level) and clear its noise filter states;
  - release its tone envelope fast (`tone-common.md`);
  - lose all its pending echo repeats.
  The click of a choked channel is not cut. The hit channel itself starts normally and keeps its own pending repeats.
- **Group with exactly one member**: a hit on it cancels the pending echo repeats of all other channels and leaves their sounding voices alone.
- Timing: the choke is applied at the same boundary as the hitting channel's voice start, before it (step 2 above). The original applies it with a few milliseconds of non-deterministic delay; that is not reproduced.
- Starts at the same boundary are handled in order, each hit choking first: when two members are hit together, the later one chokes the earlier one, and an echo repeat of a member that starts after a choking hit at that boundary is not choked. In the original every choke comes after all starts of the boundary, so two members hit together both die and such a repeat is cut. Syd Drums keeps the ordered behaviour (the last hit wins).

## 8. Things the plugin does not take from the original

- The original's per-channel MIDI channels for drum notes and its global MIDI channel default 10, its default notes 60, 62, 64, 65, 67, 69, its trigger inputs and pad sensitivity settings. Decision 4 replaces them with the note map above.
- The 1/1250 s event serialisation and the 16-frame start grid (kept only in reference mode).

## 9. Remaining gaps

None for the sound. In reference mode the phase of the 1/1250 s event serialisation relative to the frame counter is a test setting, like the echo clocks (`echo.md`, section 7); tests either keep notes at least 0.8 ms apart or set the phase.
