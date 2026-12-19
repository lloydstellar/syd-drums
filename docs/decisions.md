# Decisions

Decisions made so far. The full plan will build on these.

## 1. Name and repositories (2026-12-12)

The plugin is called **Syd Drums**.

There are two repositories:

- `syd-drums-research` (private, never public): Clavia's firmware, updater, manual, factory banks, decompiled code and analysis notes. This is the reverse-engineering side.
- `syd-drums` (this repository; private now, public at release): only our own code, a functional spec and tests.

Rules for this repository:

- No firmware, decompiled code or Clavia files, and no tables copied from the firmware. Tables are generated from formulas fitted to the measured ones.
- Clavia's factory programs ship unchanged as a separate bank (see decision 13). Users can also import their own `.nd2_bank` files.
- No "Nord" in the product name, UI or visual design.
- The history is audited before the repository goes public.

## 2. Own code, written from the research (2026-12-12, relaxed later the same day)

The research produces a functional spec: parameters, ranges, curves, and the DSP algorithms described as math and prose. The plugin is implemented from that spec. Where the spec leaves something open (for example an exactness detail), the implementer may look at the research notes, including the detailed ones.

The rule that stays: no Clavia code goes into the plugin or this repository. Nothing is translated one to one from the decompiled firmware, no firmware tables are copied (they are regenerated from formulas or fitted constants), and no firmware addresses or disassembly appear here. Syd Drums is our own code with the same behaviour.

Earlier today the plan was a strict clean room (separate people for research and implementation, spec as the only bridge). Erik chose the lighter rule above; the strict version gives a stronger legal position, the lighter one is faster and makes an exact match easier.

## 3. Reference for testing: emulator (2026-12-12)

The original hardware is broken, so all testing runs on a laptop. The reference is an emulator of the original dsPIC33 firmware, kept in the research repository and never shipped. Every DSP block in Syd Drums is compared against its output. Old recordings of the hardware, if any turn up, are used for an extra listening check of the analog output stage.

## 4. Triggering: from the DAW over MIDI, no built-in sequencer (2026-12-12)

Syd Drums has no built-in step sequencer in version 1. The DAW plays it over MIDI. The main target is Ableton Live 12.4.

Why: Live's clip editor, probability, groove pool, MIDI transformations and arrangement already do more than a built-in sequencer could. There is no tempo or transport sync to get wrong, and the time goes into the sound instead.

How it works:

- **Fixed note map**: channels 1 to 6 on C1 to F1 (MIDI notes 36 to 41), the same layout Ableton's Drum Rack uses, so pads and Push work without setup.
- **Clear in the UI**: every channel shows its note name and a light that flashes on each incoming hit.
- **Learn**: each channel has a learn button to assign a different note.
- **Velocity is the accent**: velocity drives level and most envelope depths (filter, timbre, bend, punch, the low-velocity decay). Each channel has a selectable velocity curve.
- **Chromatic mode (optional, per channel)**: the channel listens on its own MIDI channel and the note number sets the tone pitch, for melodic toms or bass-drum lines.
- **Per-hit variation (later, optional)**: MPE / VST3 note expression, so values such as slide and pressure per note can change parameters like decay or pitch for a single hit. This gives step-sequencer style "parameter locks" straight from the clip editor, without automation lanes.

## 5. Interface design process: Impeccable, choose from examples (2026-12-12)

The interface is designed only after the parameter list is final. The rule for that list: every sound parameter gets its own visible control, so there are no shift keys and no menu diving.

Steps:

1. **Parameter inventory**: the final list of everything that must be on screen, grouped per channel (Tone, Noise, Click, effects, mix) plus global controls, with ranges and which ones the DAW can automate.
2. **Design directions with Impeccable**: several distinct interface examples made with the Impeccable design workflow, published together on one web page so they can be compared side by side.
3. **Choice**: Erik picks a direction (or combines parts of several). That choice is recorded here.
4. **Build**: the chosen direction is worked out in detail and then implemented in the plugin.

## 6. Update check, shared with the other Lloyd Stellar plug-ins (2026-12-12)

Syd Drums includes [lloydstellar/update-check](https://github.com/lloydstellar/update-check), the same update check as the other Lloyd Stellar plug-ins (Thrift Store FM, Syd Vocoder and others): at most one request a day per computer for all plug-ins together, nothing about the user sent or kept, no downloads or installs.

What this means for Syd Drums:

- **Framework**: update-check requires JUCE and CMake, so Syd Drums is built with JUCE and CMake.
- **Integration**: `FetchContent` on a tagged release of update-check, `lloydstellar_add_update_check(SydDrums)`, `NEEDS_CURL TRUE` in `juce_add_plugin` (libcurl headers needed on Linux builds).
- **Id**: `syd-drums`, matching the page `lloydstellar.nl/syd-drums.html`. The release process adds `"syd-drums": "x.y.z"` to `updates.json` after the packages are online.
- **UI**: a small "UPDATE x.y.z" notice that opens the download page, plus a "Check for updates" toggle in the plug-in's menu. Both get a place in the interface design (decision 5).
- **Tests and CI**: `LLOYDSTELLAR_NO_UPDATE_CHECK=1` is set for CI and pluginval runs. The editor only starts the check when it runs inside a host.

## 7. License: AGPLv3 (2026-12-12)

Syd Drums is licensed under the GNU Affero General Public License v3.0, the same as Thrift Store FM. It fits JUCE's free open-source license (AGPLv3), and update-check is MIT, which is compatible. Any third-party code added later must be AGPLv3-compatible.

## 8. Known quirks of the original: fix, don't copy (2026-12-12)

Where the original engine has a plain bug, Syd Drums fixes it instead of reproducing it. The first one: the original's level smoothing rounds down, so after a program change a rising level settles slightly short of its target. Very low channel levels come out silent and low levels a couple of dB too quiet. Syd Drums' level smoothing reaches the exact target.

Deliberate character (saturation, the distortion curves, the echo that re-triggers the voice) is reproduced as is. Each quirk found later gets an entry here with the choice made.

Timing quirks, all fixed (2026-12-12). They come from the original hardware's limits, not from its sound design:

- **Note starts**: the original starts voices on a 2380 Hz grid, up to 0.4 ms late. Syd Drums starts them sample-accurately at the MIDI event's position in the buffer.
- **Simultaneous notes**: the original handles one MIDI event per 0.8 ms, so six hits at once spread over about 5 ms. Syd Drums starts them together.
- **Echo timing**: the original quantizes repeats to a 750 Hz clock, spaces simultaneous repeats 2.5 ms apart and drifts slightly. Syd Drums places every repeat exactly on the tempo grid. The echo's character (re-triggering the voice, the feedback curve, fixed repeat counts) stays the same.

Kept as in the original, with an option (2026-12-12):

- **Shared noise streams**: the original has two noise streams for six channels (channels 1, 3, 5 share one, channels 2, 4, 6 the other). Layered noise on channels of the same group adds up correlated (+6 dB instead of +3 dB) and stays mono when panned apart. Syd Drums reproduces this by default. A global option "Independent noise per channel" gives each channel its own stream for a wider stereo image.

Rule for every quirk (Erik, 2026-12-12): if it shapes the sound, keep it; if it is only a nuisance and you can't hear it in the sound, fix it.

Two tone-model quirks checked against that rule, both kept because each changes what you hear:

- **Faster Dec Lo on H1 and t1**: on these two waves the Dec Lo part of a linear decay runs twice as fast as on the other waves. It shapes their decay, and the factory presets were voiced with it.
- **Punch threshold on retrigger (A2, A3, A6)**: on a fast retrigger the original scales the old punch part once more, which moves the point where the oscillator phase is reset. It changes how rolls and flams on these waves sound.

A third item, "no random variation on a hit into a silent channel", is withdrawn (2026-12-12). It said that once a channel had decayed by 96 dB or more the original applied no per-hit variation, so isolated hits in a sparse pattern would all sound the same. That reading came from an error in the emulator we checked against: it wrapped a shift count of 16 to 0. With the chip maker's instruction semantics the original does vary such hits, fully: the variation grows as the previous sound decays (half depth after about 6 dB, practically full after 30 dB) and stays full for a channel that has gone silent. The same error made a fully decayed channel carry a phantom old level into the next hit and kept a decayed bend envelope from re-arming on a soft hit. The spec now follows the instruction semantics everywhere (spec README, gap 9).

Correction lists: the five design curves without a closed formula (waveshaper, drive, makeup, EQ band gain, EQ high-Q frequencies) stay in the public spec as a fitted formula plus a short list of one-step corrections, so the engine matches the original bit for bit. The corrections are adjustments to our formula, not copied table values.

## 9. Brand: logo and colours (2026-12-12)

Erik made the logo: [assets/brand/syd-drums-logo.png](../assets/brand/syd-drums-logo.png) (4178 x 896, white lowercase "syd drums" with the line "lloyd stellar percussion plugin" on red).

- **Background red**: `#B9031A`, measured from the logo. This is the reference red for the plugin interface, the manual and the website page.
- **Foreground**: white (`#FFFFFF`).
- The logo is the input for the Impeccable design step (decision 5): every design direction uses this red and the logo, and the manual and other documents follow the same colours.
- **Interface typeface**: one of four free fonts that echo the logo's Eurostile Extended style. Eurostile itself is commercial and can't be embedded in a plugin. All four are under the SIL Open Font License, so they can be built into the plugin (the license text goes into `THIRD-PARTY-NOTICES.txt`):
  - **Michroma**: closest to Eurostile Extended in shape and width; lowercase drawn at capital height. Best for headings and the logo-like elements, too wide for small labels.
  - **Electrolize**: the same rounded square corners, with real lowercase ascenders and descenders.
  - **Jura** and **Exo 2**: similar technical geometry, full lowercase and several weights; the most legible at small sizes for labels and values.
  
  Impeccable picks from these four for headings and display elements.
- **Control labels and values**: a DIN 1451 style face (the classic panel-print look, chosen for legibility at small sizes). Free options that can be built into the plugin:
  - **D-DIN Condensed** (SIL Open Font License): an open digitisation of DIN 1451.
  - **Barlow Condensed** (SIL Open Font License), weight Medium 500 or SemiBold 600: DIN geometry with slightly rounded corners, renders crisply at small sizes. Thrift Store FM already uses Barlow.
  
  Labels are set in capitals, Medium weight (never Thin or Light, so white text stays sharp on a dark background), with extra letter spacing of about +30 to +50 (0.03 to 0.05 em). Values use the same face; digits should have a fixed width so numbers don't jump while turning a knob. Bahnschrift is fine for design sketches on Windows but can't be shipped (Windows license). Legibility of small labels and values comes first.
- The interface is designed from scratch as a modern VST3/AU plugin and looks nothing like the hardware's panel.

## 10. Engine details (2026-12-12)

- **Bend limit**: on the FM and partial-bank waves the original never limits upward bends. Syd Drums keeps that behaviour.
- **Random variation per hit**: the partial bank, r1/r2 and some FM waves vary their partial levels randomly on every hit. Syd Drums keeps this with its own simple random generator (a small xorshift-style generator). The statistics match the original; the exact sequence doesn't need to.
- **Hidden waves**: wave codes 19 and 20 are complete waves that the original's panel skips. Syd Drums offers them as two extra waves after the 38 originals.
- **No hardware material**: there are no `.nd2_bank` backups or recordings of Erik's unit. The reference emulator and the factory banks are the only test material.

## 11. User bank (2026-12-12)

A USER bank where people store their own kits, as in Thrift Store FM: JSON in `Lloyd Stellar/Syd Drums/` in the user's data folder (Windows `%APPDATA%`, macOS `~/Library/Application Support`, Linux `~/.config`), shared between projects. Empty slots are called INIT.

## 12. Randomizer: simple, for people who don't program synths (2026-12-12)

The randomizer is for people who don't know how to program this synth but want to find interesting sounds and keep them. It stays simple:

- **One button per channel** gives that channel a new random sound. **One button for the whole kit** does all six channels at once.
- Values are drawn from real factory sounds (1,200 channel sounds across the 200 programs), so the results stay usable instead of pure noise.
- **Undo** steps back to the previous sound, so trying is risk-free.
- A sound you like is stored in the USER bank (decision 11) like any other kit.
- No locks, sections or settings. It's part of version 1.

## 13. Preset banks (2026-12-12)

- **FACTORY**: the 200 programs from Clavia's free Nord Drum 2 factory banks (v2.16), with unchanged sound settings. The originals have no names (only bank and program numbers), so every program gets a name of our own, and the order may change. They live in a separate data file, so the bank can be removed quickly if Clavia ever objects. `docs/presets.md` records where each program comes from (original bank and program number), what we named it, and the credit to Clavia.
- **TECHNO/ELECTRO**: based on the free artist banks on nordkeyboards.com by Andreas Tilliander and Boska, the most electronic of the five. The sound settings stay unchanged; every kit gets a name of our own and the order changes. `docs/presets.md` states for each kit which artist bank it is based on, with credit to the artist. Gaps are filled with sounds we make ourselves, as with Thrift Store FM.
- Only the sounds (kits) are used. Syd Drums offers no patterns or sequences: the DAW plays it over MIDI (decision 4).
- **USER**: see decision 11.

Why: whether synth presets are protected by copyright is untested in court. Clavia hands out the factory banks for free, Thrift Store FM ships its ROM presets the same way, and tweaking the sounds would not make them safer, only worse.


## 14. Interface details and mouse handling (2026-12-12)

Input for the Impeccable designs (decision 5) and for building the real interface. Everything works with the mouse alone, because in a DAW the keyboard often belongs to the host.

- **Link**: `lloydstellar.nl` in the bottom-right corner, opening the website.
- **Knobs and sliders**: vertical drag changes the value; drag with Shift held for fine steps; the mouse wheel works too (with Shift for fine steps).
- **Reset**: double-click a control to return it to its default value. Ctrl-click (Cmd-click on macOS) does the same, as in many other plugins.
- **Exact values**: click the value read-out to type a number.
- **Lists and switches** (wave, filter type, click type, distortion type and other stepped choices): drag up/down or use the mouse wheel to step through them; a click opens the full list to pick from directly.
- **Preset browser**: drag up/down on the preset name or use the mouse wheel to step through presets, previous/next arrows next to it, a click opens the browser (decision 22).
- **Right-click menu** on every control: reset to default, MIDI learn, copy and paste the value, plus the host's own automation entries where the host offers them.
- **Hover**: a tooltip with the parameter's name, value and unit.
- **Audition**: clicking a channel's hit light plays that channel at a medium velocity, so sounds can be tried without a MIDI clip.
- **Channels**: copy and paste a whole channel, also between kits.
- **Undo/redo** for edits and randomizer steps (decision 12).

## 15. Interface layout: a tab per channel, structure learned from an existing editor (2026-12-12)

Reference: the third-party "Editor for Nord Drum 2" (nord-drum-editor.jimdofree.com). A screenshot is kept privately in the research repository (`work/notes/ui-reference/`), not here. We don't copy its look; we learn from its structure.

What works in that editor and carries over:

- **Grouping follows the engine**: per sound a NOISE block (filter freq, filter env, attack/rate, decay, resonance, dec lo, plus filter type, decay type and attack mode), a large MIX knob between noise and tone, a TONE block (dec lo, timbre, decay, punch, decay type, wave; spectra, timbre env, timbre decay, bend, bend time, pitch), a CLICK block (level, type) and an effects/mix block (distortion amount and type, EQ gain and frequency, echo feedback and amount, level, pan).
- **No hidden layers**: every parameter has its own control; stepped choices (filter type, wave, click type) show their current value in a small read-out.
- **Per-sound actions**: random, save and load on each sound, and a kit-level save/load.
- **A read-out of the last touched parameter** with its name and value.

What it gets wrong, and what Syd Drums does instead:

- **All six sounds on one page** makes every control tiny (about 210 controls). Syd Drums uses **a tab per channel**: a row of six channel tabs along the top, and the selected channel shown large below, with all its controls.
- **Each tab is a small channel strip**, not just a label: channel number and name, MIDI note (C1 to F1), a hit light that also auditions the sound when clicked (decision 14), mute and solo, and a level meter. So the whole kit stays visible while one channel is edited.
- **A KIT tab next to the six channel tabs**: six columns with the 8 quick controls per channel (decision from the UI research), level, pan and mute group, for quick kit-wide adjustments.
- **Cryptic labels** (F-FQ, ANMT, T-DEC) become short readable words in the DIN label font (decision 9): FREQ, AMOUNT, TIMBRE DECAY. The parameter read-out shows the full name.
- **Labels that change with the wave**: Spectra and Timbre mean something different per wave (detune, pulse width, FM ratio, resonance centre; filter, FM amount, oscillator mix). The label above the knob follows the selected wave, and controls a wave doesn't use (Timbre on A1) are shown greyed out.
- **Values with units**: pitch as note name plus Hz, times in ms or s, cutoff and EQ in Hz, gain in dB, wave names in full next to the code ("A3 Saw").
- **Visual feedback the editor lacks**: a drawing of the noise envelope (attack, decay, type, LFO and clap modes), the tone decay and the filter curve, updating while you turn a knob.
- **Missing parameters** in that editor (echo tempo, filter env polarity shown clearly, mute group, velocity curve, MIDI note) all get a visible place.
- **Signal-flow order inside a channel**, left to right: TONE, MIX, NOISE, CLICK, then DIST, EQ, ECHO and OUTPUT (level, pan).

## 16. macOS installer and when to build for macOS and Windows (2026-12-12)

- **macOS package**: the macOS build produces a `.pkg` installer, as in Thrift Store FM (`packaging/macos/make-pkg.sh`). It installs the VST3 in `/Library/Audio/Plug-Ins/VST3`, the AU in `/Library/Audio/Plug-Ins/Components` and the Standalone app in `/Applications`, each one optional in the installer. The bundles are ad-hoc signed; the AU carries the `network.client` entitlement so the update check works in sandboxed hosts (Logic on Apple Silicon). Without an Apple Developer account the package is not notarized, so the installation instructions explain how to allow it in macOS.
- **Timing**: macOS and Windows builds start once the repository is public. GitHub-hosted runners (including macOS and Windows) are free for public repositories, while a private repository uses paid minutes, with macOS the most expensive. Until then development and testing happen on Linux.
- **How**: both through GitHub workflows that only start by hand (`workflow_dispatch`), never on every push. Windows can also be built on Erik's own PC with `scripts/build-windows.ps1` (see `docs/BUILD_WINDOWS.md`).
- **Consequence**: to test the macOS and Windows builds before version 1.0, the repository goes public at a beta (0.x) once the history audit is done, not only at the final release.

## 17. Parameter inventory questions (2026-12-12)

The five open questions of the parameter inventory (`docs/spec/parameters.md`), answered:

- **Single channel mode is a second plugin**, "Syd Drums Single", built from the same code. A plugin can't change its parameter list while it runs, so a mode inside the main plugin would still show all 215 parameters. The Single plugin has one channel's parameters plus Master and the echo settings: 37 in total, under Live's limit of 64, so Live and Push show them all without configuring. It leaves out Independent Noise, Mute, Solo and the output selector.
- **One global echo tempo with Sync to the host.** The original plays every echo at channel 1's tempo and ignores the tempo stored in channels 2 to 6. Syd Drums therefore drops the per-channel tempo and has three global parameters: Echo Sync (on by default), Echo Tempo (used when Sync is off or the host gives no tempo) and Echo Division (1/2 to 1/32 with dotted and triplet values, default 1/4, which is one beat as on the original). Importing a `.nd2p` program takes channel 1's tempo. Echo Tempo is part of a kit; Sync and Division are the user's setup. The division was added because repeats on quarter notes only would be too limited with Sync on.
- **No reception of the original's MIDI CC messages** in version 1. Live's own mapping and automation cover it. The CC numbers stay in the spec for a possible later option.
- **Master Level defaults to 127** (0 dB), the same as the original at full master, so factory kits keep their level.
- **An output selector per channel**: MAIN or OUT 1 to 6, default MAIN. A channel sent to its own output leaves the main mix, the way most drum plugins work in Live. Several channels may share an output. The setting is saved with the plugin state, not in kit presets, and is not automatable. Master applies to every output, and each output clips on its own.

## 18. Interface look: Club flyer (2026-12-12)

Erik picked the "Club flyer" direction from the Impeccable decision page, over "Machine labels" (light grey with red ID plates) and the usual dark grey plugin look.

- The whole window is one flat red sheet in the brand red `#B9031A` with white type, set on a strict column grid like a techno night flyer. Pale red `#F6C7CD` for secondary labels, deep red `#8E0214` for muted columns, near-black only for the status strip (hit lights and meters), yellow only for clipping.
- Michroma for the channel numerals, the preset name and the read-out; Barlow Condensed Medium in capitals for labels and values (decision 9).
- Knobs are thin white arcs, flat, no 3D or shadows; 1 px white lines divide the columns.
- The KIT page leads, because balancing the kit is the main task. Six columns, each headed by a huge channel numeral, with name, note, mute and solo, the eight quick knobs and level with pan. A muted column turns deep red.
- Each channel page keeps the same strip and header and shows all controls in signal-flow order: TONE (with the wave name in full and labels that follow the wave), MIX, NOISE, then CLICK, DIST, EQ, ECHO and OUTPUT, with drawings of the tone and noise envelopes.
- Known risk, to check in the JUCE build at laptop size: small white values on full red can tire the eyes in long sessions.
- Sketches: `docs/design/kit-page.html` and `docs/design/channel-page.html` (the two directions not chosen are kept next to them). Product facts for the design process: `PRODUCT.md`; the direction contract: `.impeccable/surfaces/`.

## 19. Channel names, logo tagline, testing in Live (2026-12-13)

- **Channel names**: every channel gets a name the user can edit (up to 16 characters, capitals). It is saved with the kit (kit presets, the USER bank, the plugin state) and with channel presets. The built-in FACTORY and TECHNO/ELECTRO kits get names filled in automatically from the sound of each channel (KICK, SNARE, CLAP, HAT, TOM, PERC and so on), using the classification made for the preset banks. Kits imported from `.nd2p`, `.nd2_bank` or SysEx have no names; an empty name shows the wave read-out instead ("d4 DRUM HEAD 4"). Exporting to `.nd2p` drops the names, because the format has no place for them.
- **Logo tagline**: the logo stays as it is at every window size, even where the line "lloyd stellar percussion plugin" becomes too small to read.
- **Testing in Live**: Erik tests the plugin in Ableton Live on his Windows PC, built there with `scripts/build-windows.ps1` (`docs/BUILD_WINDOWS.md`).

## 20. Chromatic channels and kit loads in the host (2026-12-13)

- A channel with Chromatic on leaves the note map: it plays only notes on its own Chromatic MIDI Channel, never its MIDI Note on the global channel (decision 4, voice.md 2.1).
- Syd Drums Single plays every note on every MIDI channel, so it has no Chromatic MIDI Channel row.
- Loading a kit tells the host about each changed parameter separately (about 200 changes), a JUCE limitation. The sound is right either way. This stays unless the test in Live shows slow preset loads or a cluttered undo history.

## 21. Colour themes, measured level drawings, echo tempo on the channel page (2026-12-13)

From Erik's first test in Ableton Live on Windows.

- **Three themes**: red (the Club flyer of decision 18, the default and unchanged), black (white type and controls on near-black `#0B0B0C`) and white (black type and controls on white). Everything that was white becomes the theme's ink; the pale and deep reds become greys. The logo follows: it is drawn as a mask of the logo file (white type on `#B9031A`, the blend factor of each pixel as its alpha) in the theme's ink on the theme's ground, so the red theme looks exactly as before. The status strip, menus and tooltips stay dark in every theme, and Clip Yellow stays the clip lamp. The black and white themes use no red: there is nothing in them that red would mean.
- **Choosing**: two small squares at the right end of the header, above the page switch, show the two themes not in use. The choice is remembered per user in `Interface.settings` (next to the window size), shared by every instance and both plugins; open editors switch with it.
- **Level drawings**: the tone and noise drawings rescaled their time axis to fit the decay, so turning a decay knob mainly changed the scale, and the tone curve was the same formula for every wave. They now use fixed axes (time 1 ms to 20 s on a log scale, level 0 to -60 dB) and are measured: a hit of the channel's sound at full velocity (and at velocity 40 when Dec Lo is on) is rendered on an engine of its own, on a background thread, and the tone output and the noise envelope are measured. The decay time is marked on the curve with the value the knob shows. The filter curve has a fixed frequency axis (20 Hz to 20 kHz) and the gain law of each type (noise.md 5.4), so resonance and type change its level as in the engine.
- **Echo tempo on the channel page**: the ECHO block shows and edits the global Sync, Division and Tempo (decision 17) with the same controls as the KIT page, marked "TEMPO · ALL CHANNELS". Feedback and Amount stay per channel. Division is greyed while Sync is off, Tempo while it is on.

## 22. Preset browser with preview (2026-12-13)

- **One browser instead of the preset menus**: a click on the preset name opens it over the page, below the status strip and the header; Escape, CLOSE or another click on the name closes it. MENU keeps save, init, import, undo and the update check.
- **KITS** lists FACTORY, TECHNO/ELECTRO and USER as plain sections with their groups as headings, each kit with its six channel names. **SOUNDS** lists the sound library: every distinct channel of the channel presets and the kits (1,591 sounds in `presets/sounds.json`), plus the channels of the USER bank's kits, filtered by role (KICK, SNARE, CLAP, HAT and so on). A sound loads into the channel chosen under LOAD INTO and keeps that channel's MIDI note, output, mute and solo. Syd Drums Single has only SOUNDS, and its arrows step through the whole library.
- **Preview**: a click or the up/down keys play the kit or sound on an engine of its own, mixed into the main output; nothing is loaded and the kit, undo history, meters and hit lights stay as they are. A double-click, Enter or LOAD loads it as one undo step.
- **RANDOM KIT** names the kit "RANDOM KIT" in the header (no bank position or changed dot); undo brings back the preset it came from.
- TECHNO/ELECTRO's group "Kits" is now called "Clean".

## 23. Master effects for version 0.10.0 (2026-12-14)

Erik asked for master effects in the side column that make the drums sound fuller and harder, with the Drive, Transients, Crunch and Compressor controls of Ableton Live's Drum Buss as the model. They are not part of the original instrument.

- **Four knobs**: COMPRESSOR, DRIVE, CRUNCH and TRANSIENTS, in that signal order (the order Drum Buss uses). Compressor is an amount (0 to 100 %) where Drum Buss has an on/off switch, so all four are knobs. Transients runs from -100 % to +100 % with OFF in the middle; positive values raise attack and sustain, negative values add a little attack and shorten the sustain, as Ableton describes it.
- **Off by default**, and off means untouched: with all four at OFF the main output is passed through bit for bit, so factory kits and existing projects sound exactly as before. Turning one on fades the effects in over 20 ms; turning the last one off fades them out and bypasses them.
- **Main output only.** Channels on OUT 1..6 skip the effects. Master Level comes before them and works like an input trim: lower it and Compressor and Drive work less hard.
- **Our own processing**, written from Ableton's public descriptions (manual, Cycling '74 reference, articles; sources in `docs/spec/master-fx.md`). No numbers for the original device are published, so the voicing was set by measuring renders of factory kits: at 50 % each effect changes the level by a few dB, and the four together at 100 % stay under +2 dBFS on the kits measured. Drive and Crunch run oversampled (4x up to 50 kHz).
- **Not part of a kit**, like Master Level and Echo Sync: loading a kit or sound keeps them. They are host parameters (`master_compressor`, `master_drive`, `master_crunch`, `master_transients`, global numbers 6 to 9, version hint 2), listed after channel 6 so the positions of the 0.9 parameters stay as they were. Syd Drums now has 219 host parameters and Syd Drums Single 41, plus JUCE's Bypass.
- **Place**: a MASTER FX block of two rows of two knobs in the side column of every page, above LAST TOUCHED. Its caption is set in the ink while any effect is on, so it shows from every page. In Syd Drums it is marked MAIN OUT.
- **Meters**: while the effects are active, the main meter and the clip light read the output after them.
- Left out for now: Drum Buss's distortion types, Trim, Damp, Boom, Output and Dry/Wet.

## 24. Master effects in kits, KEEP MASTER FX, USER sounds in Syd Drums Single (2026-12-19)

Two requests from a user (by mail, after 0.10.1), worked out with Erik for 0.11.0.

- **Kits store the master effects.** SAVE puts the four master effect values in the kit (`master_compressor` .. `master_transients` in the kit JSON, next to `echo_tempo`). Version 0.10.0 ignores the extra keys, so a USER bank stays readable by both versions. A kit stored without them (the built-in banks, USER kits saved with 0.10.0, imports) counts as all OFF.
- **KEEP MASTER FX.** A slide switch under the MASTER FX knobs, on every page, labelled KEEP FX WHEN LOADING KITS (Syd Drums Single: SOUNDS), with a tooltip that explains both positions. On, a kit or sound load leaves the master effects as they are, as in 0.10.0. Off, each kit brings its own master effects; built-in kits and other kits without stored effects turn them off until the user saves the kit with effects. On by default, and on for every state from before 0.11.0, so existing projects work and sound as before. It is plugin state (the SETUP entry `keepMasterFx`), not a host parameter and not an undo step; a kit load it governs is one undo step that includes the effects. The "changed" dot counts the effects only while the switch is off. Master Level stays out of kits.
- **A restored state never takes effects from a kit.** The four values are host parameters of the state; `setStateInformation` restores them directly and does not go through a kit load. Apart from the new SETUP entry the state format is unchanged since 0.10.0; the self test restores a state without that entry and checks it renders bit for bit like the same state with it.
- **USER sounds in Syd Drums Single.** SAVE SOUND on the page and Save sound... in MENU store the sound, its name (also its channel name) and the four master effects in one of 100 slots in `User Sounds.json` next to the USER bank. They show in the browser as their own group USER, after the roles; the arrows step through them when a USER sound is loaded. With KEEP MASTER FX off, a USER sound brings its effects and a built-in sound turns them off. Syd Drums does not save or list single sounds; a sound loaded into one of its channels never changes the master effects, which act on the whole kit.
- **Left as it is:** the browser's preview plays through the master effects that are on at that moment, also when KEEP MASTER FX is off and the kit or sound would bring others.

## 25. Outputs in one step and a default setup for new instances (2026-12-19)

A Reaper user routes the six channels to their own tracks and has to set it up again in every new project. Syd Drums keeps OUTPUT per channel in the project state, but a new instance always started with everything on MAIN. Other drum plugins offer one command for "everything to its own output" (Superior Drummer 3, Steven Slate Drums, Addictive Drums 2), and Kontakt can save its output setup as the default for new instances.

- **MENU > Outputs**: "Each channel to its own output (1 to OUT 1, 2 to OUT 2, ...)" and "All channels to the main output". Not an undo step, like the other setup rows.
- **MENU > Default setup**: "Use this setup for every new Syd Drums" stores the MIDI notes, chromatic settings, outputs and MIDI IN in `Default Setup.json` next to the USER bank; "Use the standard setup again (notes 36 to 41, all on MAIN)" deletes it. A new instance starts with it. Velocity curves are part of the kit and stay out, and so does KEEP MASTER FX.
- **A restored state never takes the default.** `setStateInformation` first resets the setup to the standard one and then applies the state's own, so a project from any version opens exactly as it was saved, whatever default the user has.
- Syd Drums only: Syd Drums Single has no outputs or MIDI notes.
- Reaper and Live keep their own track routing; the manual points to their templates (Reaper: Track > Save tracks as track template).

