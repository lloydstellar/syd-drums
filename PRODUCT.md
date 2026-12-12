# Product

<!-- impeccable:product-schema 1 -->

## Platform

web

The shipped interface is a desktop audio plugin window drawn with JUCE (C++), not a web page. Design directions and sketches are made in HTML for comparison; the chosen one is rebuilt in JUCE at a fixed design size and scaled (resizable, HiDPI).

## Users

Erik (Lloyd Stellar) first, then other electro and techno producers. They sit at their desk in Ableton Live 12.4 building drum kits, shaping single sounds and recording automation. Confirmed: mainly studio sound design, not live performance. The window is used both on a 13 to 16 inch laptop screen next to Ableton's own windows and on a large studio monitor, so it must work around 1000 to 1200 px wide and scale up cleanly.

## Product Purpose

Syd Drums is a six-channel drum synthesizer plugin. Every sound is built from a tone (the body), filtered noise and a click. Its engine reproduces the Nord Drum 2 sample for sample, so the sound of that instrument and its factory kits comes back, with an interface that is far easier to work with than the hardware's single display and shift layers. Success: building and tweaking a kit is fast, every value is readable, and nothing is hidden behind menus.

## Positioning

A bit-exact recreation of a loved hardware drum synth's engine (40 tone waves, 36 click types, 13 noise modes, re-triggering echo, mute groups), with no samples, made for a DAW: every sound parameter has its own visible control, host automation is first class, and Live's parameter limits are planned for.

## Operating Context

- Played from Ableton over MIDI: channels on notes C1 to F1 by default, a Drum Rack per pad with the Syd Drums Single plugin, or one Syd Drums instance with six channels and optional six stereo outputs.
- Users switch between the six channels constantly, compare kits, audition hits, and record automation by touching controls (begin and end edit messages).
- Ableton's own device view and Push show parameters by name; the plugin window is where sound design happens.

## Capabilities and Constraints

- Per channel 35 host parameters: TONE (Wave, Spectra, Timbre, Timbre Env, Timbre Decay, Punch, Decay, Decay Type, Dec Lo, Pitch, Bend, Bend Time), MIX (tone against noise), NOISE (Filter Type, Freq, Res, Filter Env, Mode, Attack, Decay, Decay Type, Dec Lo), CLICK (Level, Type), DIST (Amount, Type), EQ (Freq, Gain), ECHO (Feedback, Amount), OUTPUT (Level, Pan, Mute Group, Mute, Solo). Plus per channel state: MIDI note, velocity curve, chromatic mode, output selector. Globals: Master, Independent Noise, Echo Sync, Echo Tempo, Echo Division. Full list: `docs/spec/parameters.md`.
- Spectra and Timbre mean different things per wave, so their labels follow the selected wave; unused controls are greyed out.
- Layout decided (decision 15): a row of six channel tabs, each a small strip (number and name, MIDI note, hit light that auditions when clicked, mute, solo, level meter), plus a KIT tab with eight quick controls per channel; the selected channel shown large with all its controls in signal-flow order TONE, MIX, NOISE, CLICK, DIST, EQ, ECHO, OUTPUT.
- Values with units (note name plus Hz, ms or s, Hz, dB, wave names in full), live drawings of the noise envelope, tone decay and filter curve, a read-out of the last touched parameter.
- Mouse handling (decision 14): drag and wheel on knobs, lists and the preset name; double-click resets; click to type a value; right-click menu; channel copy and paste; undo and redo.
- Preset browser: FACTORY (200 kits), TECHNO/ELECTRO (76 kits), USER bank, channel presets; a simple randomizer per channel and per kit.
- Update notice and a "Check for updates" item; a `lloydstellar.nl` link in the bottom-right corner.
- Two plugins share the interface: Syd Drums (six channels) and Syd Drums Single (one channel, no tabs or mute and solo).

## Brand Commitments

- Name "Syd Drums", maker Lloyd Stellar. Logo: `assets/brand/syd-drums-logo.png`, white lowercase "syd drums" with "lloyd stellar percussion plugin" on red.
- Reference red `#B9031A` (measured from the logo) and white. Every direction uses this red and the logo.
- Heading and display face: one of Michroma, Electrolize, Jura or Exo 2 (free Eurostile-style faces). Control labels and values: D-DIN Condensed or Barlow Condensed, Medium, capitals, letter spacing +0.03 to +0.05 em, fixed-width digits. No other faces.
- Designed from scratch as a modern plugin; it must not imitate the Nord Drum 2's hardware panel. Not affiliated with Clavia.
- All text in English.

## Evidence on Hand

- Logo file above. The full parameter list with ranges and display formulas in `docs/spec/parameters.md`. Interface and DAW research in `docs/research/ui-and-daw-research.md`. Real preset names in `src/plugin/presets/`.
- No screenshots of a finished interface exist yet; no user testimonials.

## Product Principles

1. Every sound parameter has its own visible control: no shift layers, no menu diving.
2. Readable values beat decoration: units, real frequencies and times, labels that say what a control does for the selected wave.
3. The whole kit stays in view while one channel is edited.
4. Behave like a good citizen in the DAW: automation, Push and Live's parameter view work without extra setup.
5. Keep the original sound; change only the way you reach it.

## Accessibility & Inclusion

No specific needs confirmed beyond good legibility and contrast at laptop size.
