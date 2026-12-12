# Echo

The echo has no delay line and no audio path. It re-triggers the whole channel at a lower velocity on a tempo grid, so every repeat is a fresh hit of the voice (with its envelopes, click and tone). This character is kept (decision 8); only the timing is made exact. Conventions are in `README.md`.

## 1. Parameters (per channel)

| Parameter | Stored | Meaning |
|---|---|---|
| Echo Feedback | 0..29 | 0..20: feedback mode with feedback amount 0..20. 21..29: repeat mode REP1..REP9 (`n = stored - 20` repeats) |
| Echo Amount | 0..20 | level of the repeats relative to the hit |
| Echo Tempo (global) | 0..570 | repeat tempo, 30..1000 BPM (section 2), used when Echo Sync is off |
| Echo Sync (global) | OFF, ON | ON: the repeat interval follows the host tempo and Echo Division |
| Echo Division (global) | 1/2 .. 1/32 | note value of one repeat when synced |

## 2. Tempo

```
BPM(r) = r + 30           for r <= 470         (30..500, step 1)
         2r - 440         for 471 <= r <= 520  (502..600, step 2)
         5r - 2000        for 521 <= r <= 540  (605..700, step 5)
         10r - 4700       for 541 <= r <= 570  (710..1000, step 10)
```

The repeat interval is one beat at that tempo: `P = 60 / BPM` seconds, or

```
P_frames = 60 * Fs / BPM        (a real number; 120 BPM -> 19,042.97 frames)
```

Echo BPM is stored per channel in a program (most factory channels hold 120 BPM), but the original uses **one tempo for all six channels: the Echo BPM of channel 1**. The values of channels 2..6 have no effect. Syd Drums therefore has one global Echo Tempo; importing a program takes channel 1's value, so kits play their echoes as on the original (decision 17).

**Echo Sync** (global, default ON) replaces the tempo with the host's:

```
beats(division) = 2, 1.5, 1, 2/3, 0.75, 0.5, 1/3, 0.375, 0.25, 1/6, 0.125
                  for 1/2, 1/4 D, 1/4, 1/4 T, 1/8 D, 1/8, 1/8 T, 1/16 D, 1/16, 1/16 T, 1/32
P_frames = beats * 60 * Fs / host_BPM
```

With Sync on and no host tempo available (Standalone, or a host that reports none), the Echo Tempo is used with the division applied. A synced interval is computed when it is used (at append and at each re-append, section 4), so tempo changes in the host affect the following repeats. Sync times repeats from the hit, not from the host's beat grid: a hit that is late by some milliseconds gives repeats that are late by the same amount, as on the original.

The exact tempo grid of section 5 applies only with Sync off (reference mode always has Sync off).

## 3. Feedback and amount

```
fb(0)  = 0
fb(k)  = round(28622.2782 - 29549.8399 * 0.833259^k),  k = 1..20      Q15
amt(a) = (a == 20) ? 32767 : 1638 * a                                  Q15, a = Echo Amount 0..20
```

Per repeat this is a level step of 0, -18.3, -12.2, -9.1, -7.2, -5.8, -4.9, -4.1, -3.6, -3.1, -2.8, -2.5, -2.2, -2.1, -1.9, -1.8, -1.7, -1.6, -1.5, -1.5, -1.4 dB for feedback 0..20. The `fb` formula reproduces the original's 21 values exactly (computed in double precision; no value lies within 0.1 of a rounding boundary).

## 4. Records

The echo keeps a list of pending records for the whole instrument. A record holds: channel, velocity `vel` (Q15), remaining count `rem`, pitch offset, and due time.

**On every hit of a channel** (MIDI or audition; never on a repeat), one record is appended:

- feedback mode: `vel = qmul(v, fb(Feedback))`, `rem = -1`;
- repeat mode: `vel = v`, `rem = n`;
- pitch offset = the hit's chromatic offset (`voice.md`), 0 otherwise;
- due = hit time + `P_frames` (using the current tempo, section 2).

`v` is the hit velocity after the velocity curve.

**When a record is due**, it is removed and:

1. If `vel > 519` (519/32768 = 0.0158): trigger the channel with velocity `qmul(vel, amt(Echo Amount))` if that is greater than 0, at the stored pitch offset (`voice.md`, section 5: an echo repeat).
2. Feedback mode: `vel' = floor(vel * fb(Feedback) / 32768)`; if `vel' > 519`, re-append with `vel'`.
   Repeat mode: if `rem - 1 > 0`, re-append with `rem - 1` and the same `vel`.
3. A re-appended record is due one interval later: `due' = due + P_frames`, with `P_frames` from the current tempo.

Changing a channel's Echo Feedback between the two ranges (feedback mode 0..20 and repeat mode 21..29) removes that channel's pending records. A change within a range does not.

So in feedback mode the k-th repeat has velocity about `v * fb^k * amt`, and in repeat mode all `n` repeats have velocity `v * amt`. Feedback, Amount and BPM are read when they are used (at append and at each repeat), so automating them affects the following repeats.

A new hit on a channel adds its own record next to any running ones: the repeats of earlier hits continue (the manual describes this as adding the new hit into the running repeats).

## 5. Exact tempo grid (decision 8)

- Due times are kept as exact frame positions with a fractional part (for example 64-bit fixed point with 32 fractional bits), counted from the frame position where the hit's voice started. Adding `P_frames` to the previous due time, never to "now", keeps every repeat on the grid with no drift.
- A record is processed at the first frame boundary at or after its due time, in the event step of the render order (`README.md`), and its repeat starts the voice there like a note start (`voice.md`, section 4).
- All records that are due at the same boundary are processed, in the order they were appended. Records of different channels never delay each other.
- Capacity: 256 pending records. The original has no overflow check: a 257th pending record overwrites the oldest pending one (section 7). In normal mode Syd Drums does the equivalent: when 256 records are pending, the oldest one is removed before the new one is appended.

## 6. Mute group interaction

From `voice.md`, section 7:

- A hit on a member of a mute group with two or more members removes all pending records of the other members.
- A hit on the only member of a one-member group removes the pending records of all other channels (their sounding voices are left alone).
- The hit channel keeps its own records and appends a new one.
- Echo repeats never choke and never cancel records.

## 7. Reference mode

The original quantises echo timing; reference mode reproduces it for the bit-exact comparison:

- Time is counted in ticks of a 749.9423 Hz clock (`T1`, about 50.785 frames per tick, not locked to the frame counter). The interval is `D = floor(45000 / BPM)` ticks, and `due = now_T1 + D` both at append and at re-append (so timing drifts with processing delay).
- The list is a ring of 256 entries with a write position and a read position. Appending writes at the write position and advances it, without checking the read position: when 256 records are pending, the new record overwrites the oldest one (the one at the read position), which then holds the newest record and its later due time.
- A separate 400 Hz tick looks only at the record at the read position; if it is due (wrap-safe comparison of 16-bit tick counts), it is removed and processed as in section 4, otherwise nothing happens until the next 400 Hz tick. At most one record is processed per tick, so simultaneous repeats are spaced 2.5 ms apart, and a newer record with an earlier due time waits behind an older one.
- Removing a channel's records (mute group, mode change) does not take them out of the ring: their velocity is set to 0 and they are dropped when they reach the read position (the `vel > 519` test).
- The trigger written by a processed record also sets the channel's pitch offset at once, which retunes the sounding voice for the short time until the repeat starts at the next Fs/16 boundary.
- The phases of the 749.94 Hz and 400 Hz ticks relative to each other and to the frame counter are set by the test. Any fixed phases are valid; the reference emulator has its own.

## 8. Remaining gaps

None for the sound. The phases of the two reference-mode clocks (section 7) are not a property of the original that can be measured; tests set them.
