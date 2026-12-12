# Syd Drums: interface and DAW integration research

Research date: 12 December 2026. Scope: what reviewers and users say about drum synth plugin interfaces (2023 to 2026, plus a few older reference reviews), how Ableton Live 12.4 handles instrument plugins, and what that means for Syd Drums (6 channels, about 35 parameters each, about 220 host parameters in total).

How to read this document:

- Lines marked **Fact** come from the linked source. Quotes are copied from the source as returned by the fetch tool. Forum posts are facts about what a user said, not facts about the product.
- Lines marked **Assessment** are my own reading of the evidence. They are opinions and can be argued with.
- Section 6 lists what I could not verify.

---

## 1. Ableton Live in December 2026: basic facts

| Topic | Fact | Source |
|---|---|---|
| Live 12.4 release | Released 5 May 2026 as a free update for Live 12 owners. Headline items: Link Audio, updates to Erosion, Chorus-Ensemble and Delay, Stem Separation changes, a new Learn View. | https://www.ableton.com/en/blog/live-12-4-is-out-now/ |
| Current build | The release notes list "12.4.17", dated 10 December 2026 (fix: "some AU plug-ins" failing to initialize). | https://www.ableton.com/en/release-notes/live-12/ |
| Plug-in formats | "Live supports Steinberg Media's VST plug-in format, as well as the Audio Units (AU) plug-in format (macOS only)." The manual lists VST2, VST3, AU2 and AUv3 (AUv3 since Live 11.2). | https://www.ableton.com/en/live-manual/12/using-plug-ins/ |
| CLAP | Not mentioned in the Live 12 release notes or the plug-in chapter of the manual. A CLAP request thread on Ableton's forum dates back to July 2022. Secondary 2026 articles say Live has no CLAP support and no public roadmap for it. | https://forum.ableton.com/viewtopic.php?p=1802348 , https://producergrid.com/blog/clap-plugin-format-everything-you-need-to-know/ , https://www.antarestech.com/blog/vst3-au-aax-clap-plugin-formats-2026 |
| VST2 | Steinberg stopped offering the VST2 SDK and new VST2 licence agreements in October 2018. | https://forums.steinberg.net/t/vst-2-sdk-discontinued/201774 |
| Plug-in output buses | 12.4.15: "Increased the number of audio output buses for plug-ins to a maximum of 32." | https://www.ableton.com/en/release-notes/live-12/ |
| Plug-in parameter names | 12.4: "Fixed an issue where the names for automated plug-in parameters were not restored as expected when loading a Live Set." | https://www.ableton.com/en/release-notes/live-12/ |
| VST3 editor | 12.3: "The UI of VST3 plug-ins will now animate more smoothly when changing plug-in parameters." | https://www.ableton.com/en/release-notes/live-12/ |
| Push and Max for Live | 12.4: a new Visible option lets Max for Live devices put more parameters in the Push 2/3 device view. | https://www.ableton.com/en/blog/live-12-4-is-out-now/ |
| Push 3 Standalone | Push 3 Standalone runs native devices only. The manual tells you to "freeze any tracks containing plug-ins" before moving a Set to Push. | https://www.ableton.com/en/push/manual/ (section 5.5) |

**Assessment:** For a Live 12.4 user, VST3 is the format to ship first (plus AU if the user is on macOS). CLAP is worth adding only for other hosts (Bitwig, REAPER, FL Studio); Live will not load it. VST2 is not an option for a new product. Syd Drums will not run on Push 3 in Standalone mode, so Push support means Push in Control Mode with a computer.

---

## 2. Drum plugin interfaces: what reviewers and users praise and criticise

### 2.1 Sonic Charge Microtonic (8 channels, synth + sequencer)

- **Fact:** Microtonic is an "Eight channel drum and percussion synthesizer" with "morphing, smart alteration and randomization". Formats: stand-alone, VST 2.4, VST3 and AU2 on Mac; VST 2.4/VST3 on Windows. https://soniccharge.com/microtonic
- **Fact:** The manual describes a Sound Morph slider that will "morph all drum patches of all channels simultaneously", and a "Select Channel with MIDI" option where "Microtonic will select drum channels as you trigger them from your MIDI keyboard." https://www.manualsdir.com/manuals/349731/sonic-charge-microtonic.html?page=8
- **Fact (MusicRadar review of version 3, dated 14 March 2011):** Every drum has the same synthesis module ("We love this!"), but the interface "can feel cramped at first" and shows only one drum at a time. The new matrix view that shows all eight drums at once is called "most welcome". Morph is "one of the more underwhelming features". Dragging the pattern into the host as MIDI is "surprisingly rare". Alt+click auditions an accented hit; an Edit All mode changes all unmuted drums by the same amount. Individual drum sounds can be saved separately from kits and patterns. Cons: "No output effects". https://www.musicradar.com/reviews/tech/sonic-charge-microtonic-3-398862
- **Fact (KVR forum, 2026):** user yhvh calls Microtonic easy and quick to use, "always great". https://www.kvraudio.com/forum/viewtopic.php?t=628146&start=30
- **Fact (Sonic Charge forum, 2017):** users running Microtonic in an Ableton Drum Rack asked for a single-drum version so each pad could be edited on Push. Developer Magnus Lidström agreed a single-channel version would be cleaner and said the CPU cost of idle voices is negligible. User Tom Mosler: "when you would like to control each voice using Push or inside Maschine, you need to load instance per pad." https://soniccharge.com/forum/topic/929-single-drum-version

**Assessment:** Microtonic is the closest relative of Syd Drums (same fixed per-channel architecture, similar channel count). Its strongest UI ideas are the identical per-channel layout, the all-channels matrix view, per-drum presets and MIDI drag-out. The Drum Rack/Push thread is a direct warning: a multi-channel plugin is awkward to control per pad from Push unless it can also run as a single-channel instance.

### 2.2 D16 Group Drumazon 2, Nepheton 2, Nithonat 2 (909/808/606 emulations, 2023 to 2024)

- **Fact (CDM, Drumazon 2, 2 November 2023):** the channel-strip/bus layout "takes a little getting used to at first", but then gives "a very hardware-like workflow". Main criticism: "you don't get an overview of how parts are sent to effects", no matrix view. Toggling effect slots has "a little bit of lag". "The pattern editor is just great", but there are no per-part pattern lengths. Host automation is enabled per parameter by right-clicking because there are so many parameters: "you can't map parameters directly to the host". Drum triggers can be remapped "from a keyboard overview". Scaling works "both by system resolution or as a percentage". https://cdm.link/d16-drumazon-2-909-review/
- **Fact (MusicRadar, Drumazon 2, 12 December 2023):** "inspiring, simple, powerful and flexible"; pros "Very easy to use", "Lovely sequencer"; reasons to avoid: "Nada." https://www.musicradar.com/reviews/d16-drumazon-2-review
- **Fact (CDM, Nepheton 2, 4 December 2023):** same UI as Drumazon 2, which the reviewer is "glad not to have to learn an entirely different interface"; piano-roll style pattern editor, up to 64 steps, MIDI drag-and-drop export, "new, scalable UI" with HiDPI support. https://cdm.link/nepheton2-808-plugin-review/
- **Fact (Gearnews, Nepheton 2, 4 December 2023):** voices grouped into six categories, channel strips with compression and EQ, "Tap and Randomizer functions", MIDI patterns can be dragged into the DAW. https://www.gearnews.com/d16-group-nepheton-2-is-more-versatile-than-ever
- **Fact (MusicRadar, Nithonat 2, 7 June 2024):** grid sequencer "that's easier to use" than the old 606-style one, pattern randomizer, tap recording, per-track channel strips. https://www.musicradar.com/news/d16-group-nithonat-2

**Assessment:** D16's "enable host automation per parameter" approach is one answer to large parameter counts, but it makes automation a two-step job. A consistent UI across products and a scalable window are clearly valued. The repeated complaint is missing overview (routing, sends).

### 2.3 Sugar Bytes DrumComputer (8 engines, three layers each)

- **Fact (vendor):** "8 Sound Engines, each one layering a Resonator, Wavetable/Analogue Oscillator and Resynth/Sampler"; "Intelligent Randomizers"; MIDI drag-and-drop of triggers, modulation and fills; "Multiple Audio/MIDI Outputs"; "More than 400 global presets and 450 engine presets". https://www.sugar-bytes.de/drumcomputer
- **Fact (Bedroom Producers Blog, 28 January 2020):** each sound page has a Random button driven by a Random Profile (for example kick or snare); "Make Kit" will "globally randomize settings for all eight sound pages at once"; Workflow scored 8/10 versus 10/10 for features. https://bedroomproducersblog.com/2020/01/28/sugar-bytes-drumcomputer-review/
- **Fact (Sound On Sound, April 2021, iOS version):** "the somewhat 'busy' nature of the interface", "minimalist it is not", a steep learning curve, but "the hugely creative, and often inspiring, range of randomisation options". https://www.soundonsound.com/reviews/sugar-bytes-drumcomputer

**Assessment:** Randomization that knows what kind of sound it is making (a kick profile versus a hat profile) is the feature reviewers single out. The cost is a dense UI.

### 2.4 Baby Audio Tekno (18 synthesized engines, September 2025)

- **Fact (Mixdown, 3 September 2025):** each pad shows "five 'Synthesize' parameters and five 'Effects' parameters"; it "doesn't require a user manual when you first launch it"; a "Randomize Calibration" button re-rolls the whole kit. https://mixdownmag.com.au/reviews/review-baby-audio-tekno-drum-synthesizer/
- **Fact (KVR thread, 2 to 3 September 2025):** user toitoi: "completely unnecessary and non-functional visualization from the right takes up a third of the plugin screen"; SirkusPi: the hex pad layout "doesn't match either a keyboard or any standard pad controller arrangement"; kraster asked for a way to lock engines from randomisation; m-ac: "Can we choose which pads are humanised?"; several users missed a sequencer. https://www.kvraudio.com/forum/viewtopic.php?p=9125748
- **Fact (Plugin Boutique listing, via search):** a later free v1.1 update added a sequencer. https://www.pluginboutique.com/products/15545-Tekno (not fetched directly; treat as secondary)

**Assessment:** Tekno shows that a small, curated set of controls per voice is easy to approach, and that users quickly ask for locks and per-pad scope on randomize and humanize. Decorative graphics that eat screen space and a pad layout that does not match a 4x4 controller were both held against it.

### 2.5 Waldorf Attack 3 (24 voices, 2026)

- **Fact (Synth Anatomy, 13 February 2026, updated for 3.0.1 and iPad):** "a very simple 'less is more' design without any graphics that suggest a hardware device"; freely resizable window plus zoom levels; "It's a very easy-to-use browser", but "I just wish there were arrows that let me quickly switch sounds without opening the browser"; mixer channels "spread across two pages" is a criticism; no sequencer on desktop; multi-out mode with 6 stereo outputs; update 3.0.1 made selector parameters (on/off, oscillator and filter types) automatable and added MIDI learn with min/max ranges. https://synthanatomy.com/2026/03/waldorf-attack-3-review-classic-drum-synthesizer-plugin-taken-to-2026.html

**Assessment:** Two useful lessons: users want every channel visible at once in the mixer, and they want stepped/selector parameters to be automatable too.

### 2.6 Unfiltered Audio Battalion (Plugin Alliance, 2024)

- **Fact (rekkerd.org, Wayne Taylor, 3 October 2024):** a Perform page where "every parameter on the perform page will vary its relevant parameter elsewhere in the plugin", with a commit button; "Randomisation options exist for nearly everything"; "Randomizable and parameters open to the variation knob can be locked to retain the selected value"; two macros; "8 additional output channels"; criticisms include a steep learning curve and no solo/mute clear. https://rekkerd.org/?p=272231
- **Fact (KVR, 2026):** Geomystery: "You can make organic sounding beats pretty fast." https://www.kvraudio.com/forum/viewtopic.php?t=628146&start=30

### 2.7 Okay Synthesizer Bingo (February 2026)

- **Fact (Synth Anatomy, 5 February 2026):** 64-step sequencer with "Elektron-style parameter locks", probability, ratchets; eight macros. Reader comments are split: "UI is such a mess" versus "I actually find the UI very well designed"; one commenter says engine parameters "are ranged/scaled in a way that doesn't really make sense". https://synthanatomy.com/2026/02/okay-synthesizer-bingo-a-fun-drum-machine-plugin-with-a-hybrid-engine.html
- **Fact (KVR, February 2026):** iowastate89 calls it the "most elektron-flow in a vst that I know of". https://www.kvraudio.com/forum/viewtopic.php?t=628146

**Assessment:** The parameter-scaling complaint matters for Syd Drums: decay and pitch ranges need musically useful curves, not linear 0 to 100 mappings.

### 2.8 Sample-based references: XLN XO, Algonaut Atlas 2, NI Battery 4

- **Fact (Attack Magazine, XO, 12 June 2019):** the Edit page is "a bit overwhelming at first" with "little sense of priority" (major and minor controls equally small); the reviewer singles out hot-swapping kit pieces during playback as central to the experience (paraphrased); CPU was light (about 20% for eight instances on an older laptop). https://www.attackmagazine.com/reviews/gear-software/xln-audio-xo/
- **Fact (Sound On Sound, Atlas 2, May 2022):** "you can lock pads with sounds that you like and then run the randomiser"; sounds, sequences and lanes "can be dragged out into your DAW"; con: "No pattern variations in the sequencer". https://www.soundonsound.com/reviews/algonaut-atlas-2
- **Fact (Battery 4 manual):** the Cell Matrix holds up to 128 cells (max 8 rows, 16 columns) and is "the central interface for viewing and editing the content of a Kit". https://docs.native-instruments.com/online-guides/battery-manual/en/cell-matrix

### 2.9 Kick-focused: Sonic Academy Kick 3 (October 2024)

- **Fact (KVR news, 25 October 2024):** five layers for clicks and subs, Bezier curves, zoom and pan, over 540 presets, import/export of presets, "undo/redo functionality". https://www.kvraudio.com/news/sonic-academy-releases-kick-3-62006
- **Fact (MusicRadar, original Kick):** each breakpoint in the pitch envelope "is tagged with its pitch (both note name and frequency)". https://musicradar.com/reviews/tech/sonic-academy-kick-595389
- **Fact (Gearspace user):** the Kick 3 GUI "is a huge step up from the terrible Kick 2 GUI"; complaint that level and pitch are the only parameters with an envelope. https://gearspace.com/threads/sonic-academy-kick-3.1437142/

**Assessment:** Showing pitch as a note name plus Hz is a small detail that matters for techno kicks, where the kick is tuned to the track key.

### 2.10 Hardware-as-plugin and DAW-native references

- **Fact (MusicRadar, Elektron Syntakt, 25 October 2024):** each machine "has up to eight adjustable parameters"; the sequencer has "full per-step parameter automation, probability and conditional triggers"; through Overbridge "almost all of the synth's parameters can be automated and modulated like any other VST"; "Overbridge's interface is nicely designed too." https://www.musicradar.com/reviews/elektron-syntakt
- **Fact (Elektron manuals via manualsdir):** a parameter lock is a parameter locked to a value for a specific sequencer step; the value returns to default on the next trig without a lock. https://www.manualsdir.com/manuals/657170/elektron-machinedrum.html?page=55
- **Fact (Live 12 manual, section 33.1):** Ableton's own DS drum synths expose about seven or eight controls each. DS Kick: Pitch (in Hz), Drive, OT, Attack, Click, Decay, Env, Volume. DS Clap: Sloppy, Tail, Spread, Tone, Tune, Decay, Volume. https://www.ableton.com/en/live-manual/12/max-for-live-devices/
- **Fact (Live 12 manual, section 31.4):** Drum Sampler has nine playback effects; "Each playback effect has two parameters, which can be adjusted via dedicated knobs or by using the X/Y pad." https://www.ableton.com/en/live-manual/12/live-instrument-reference/
- **Fact (Bitwig user guide):** Drum Machine is "A container that routes note signals to specific chains based on their pitch." https://www.bitwig.com/userguide/latest/drum

**Assessment:** Ableton's own drum synths fit one 8-knob bank per voice. That is the scale a Push user expects for a "quick" page.

### 2.11 Patterns across all reviews

| Pattern | Praised | Criticised |
|---|---|---|
| All voices visible at once | Microtonic matrix view, Battery cell matrix | Attack 3 mixer on two pages, Drumazon routing without overview |
| Same layout for every voice | Microtonic ("We love this!"), D16 shared UI | |
| Clear visual priority | Attack 3 "less is more" | XO "little sense of priority", Tekno visualization taking a third of the screen |
| Randomize with intelligence and locks | DrumComputer random profiles, Atlas pad lock, Battalion parameter lock | Tekno users asking for locks and per-pad scope |
| Scalable / HiDPI window | Nepheton 2, Drumazon 2, Attack 3 | |
| Fast preset stepping | | Attack 3: no next/previous arrows |
| Per-sound and per-kit presets | Microtonic 3, DrumComputer | |
| MIDI drag-out | Microtonic, D16, DrumComputer, Atlas | |
| Musically scaled ranges | | Bingo "ranged/scaled in a way that doesn't really make sense" |
| Built-in sequencer | D16, Battalion, Bingo | Tekno and Attack 3 criticised for not having one |

---

## 3. Ableton Live 12.4 integration specifics

### 3.1 How Live shows plug-in parameters

- **Fact:** "For plug-ins with up to 64 modifiable parameters, a Live panel will represent all of the parameters as horizontal sliders." "Plug-ins that contain more than 64 parameters will open with an empty panel." Section 24.1. https://www.ableton.com/en/live-manual/12/using-plug-ins/
- **Fact:** "Configure Mode allows you to customize Live's panel to show only the plug-in parameters that you need to access." Parameters are added by clicking them in the plug-in window; "certain plug-ins do not 'publish' all of their parameters to Live". Configurations are saved per instance in the Set, can be saved by putting the plug-in in a Rack, or saved as a default. Section 24.1.2. Same URL.
- **Fact:** adjusting a parameter in the plug-in window "creates temporary entries for that parameter in the clip envelope and automation choosers"; when automation recording stops, "automated parameters are automatically added to Live's panels"; in MIDI/key/Macro map mode, moving a plug-in control "will create it in Live's panel". Section 24.1.2. Same URL.
- **Fact (Ableton forum, May 2026):** a developer reports that a device's parameter list in the Live Object Model "only contains automatable parameters", and that for VST3/AU plug-ins a parameter only shows up there after it is added in Configure mode. A reply points to the `PluginAutoPopulateThreshold` option in Options.txt (default 64, max 128); the original poster says it did not work reliably for him. https://forum.ableton.com/viewtopic.php?p=1837238
- **Fact (JUCE forum, January 2023):** with an AUv2 build, touching a meta parameter in Configure mode made Live add every parameter that the meta parameter changes; the VST3 build behaved correctly. Workarounds discussed: keep internal values out of the host parameter list. https://forum.juce.com/t/meta-parameters-and-abletons-configure-mode/54737

**Assessment:** With about 220 parameters, Syd Drums will open in Live with an empty device panel. That is a poor first impression on Push, because Push shows what is in that panel. Two practical fixes: (1) make sure every GUI gesture sends proper begin/perform/end edit calls so that touching a knob immediately creates a Live entry, and (2) ship ready-made Live Rack presets (.adg) in which the plug-in is already configured and macros are mapped. The second one has to be made by hand in Live, once per release.

### 3.2 Push

- **Fact (Live 12 manual, Using Push 2, 36.10):** Device Mode lets the encoders control "parameters in Live's devices and third-party plug-ins." https://www.ableton.com/en/live-manual/12/using-push-2/
- **Fact (Ableton forum, user reports):** plug-in parameters inside a rack appear on Push in banks of 8, and the bank layout follows the order set in Configure; parameters can be dragged within or across banks. https://forum.ableton.com/viewtopic.php?t=251582
- **Fact (Push 3 manual, 2.2.2):** pads have three Expression Modes, "MPE, Poly Aftertouch, and Mono Aftertouch"; MPE is the default. Section 6.6: "Live 11.3.2 now includes MPE Drum Kits specifically designed to take full advantage of Push's MPE-enabled pad grid." https://www.ableton.com/en/push/manual/
- **Fact (Push 3 manual, 4.3 and 6.3):** each Drum Rack pad "is assigned to a specific MIDI note"; pads can join "one of sixteen choke groups"; the grid can show up to 64 filled pads. Same URL.
- **Fact (Sonic Charge forum, 2017):** a user describes Push's 128-parameter limit forcing a choice about which Microtonic voices get controls. This is a user claim from 2017; I did not find current Ableton documentation of a Push parameter cap. https://soniccharge.com/forum/topic/929-single-drum-version

**Assessment:** Order the host parameters so that the first 8 of each channel are the "quick page" (see section 4.2). Even if Live does not use the plug-in's own order directly, a sensible default order makes the Configure step and the shipped .adg presets easier to build.

### 3.3 Drum Rack and note mapping

- **Fact (Live 12 manual, 25.6):** "Each pad represents one of the 128 available MIDI notes." Chains have Receive (incoming note) and Play (outgoing note) choosers, and "The Choke chooser allows you to set a chain to one of sixteen choke groups." Racks can have "up to 16 Macro Controls" (8 shown by default), a Rand button that randomizes mapped macros, and Macro Variations. https://www.ableton.com/en/live-manual/12/instrument-drum-and-effect-racks/
- **Fact:** Live names MIDI note 60 "C3" (Sound On Sound, August 2015: "Live calls it C3"). https://www.soundonsound.com/techniques/making-notes-0 . So MIDI note 36 is C1 in Live.
- **Fact (NI community post, via search):** the 16-pad Drum Rack view runs chromatically from C1 to D#2 (MIDI 36 to 51), starting bottom left. https://community.native-instruments.com/discussion/comment/24416 (secondary source)
- **Fact (General MIDI percussion map):** 36 bass drum, 37 side stick, 38 snare, 39 hand clap, 40 electric snare/rimshot, 42 closed hi-hat, 44 pedal hi-hat, 46 open hi-hat, 49 crash. https://en.wikipedia.org/wiki/General_MIDI
- **Fact (Sound On Sound, Live 12 Drum Racks Revisited, July 2025):** "Extract Chain" gives a chain "a new channel in the mixer"; each pad hosts its own device chain; Drum Sampler arrived in Live 12.1. https://www.soundonsound.com/techniques/live-12-drum-racks-revisited

**One instance per pad versus one multi-output instance**

- **Fact (Live manual, Routing and I/O, 17.5.2.6):** for multi-timbral plug-ins, the main outputs go to the hosting track and "Only auxiliary outputs are available to the External Instrument device." Auxiliary outputs are picked up by setting an audio track's input to the instrument track and choosing the output in Input Channel. https://www.ableton.com/en/manual/routing-and-i-o/
- **Fact (Sonic Charge forum, 2017):** the common workaround is one multi-out instance on pad 1 and External Instrument devices on the other pads; per-pad Push control then needs one instance per pad. https://soniccharge.com/forum/topic/929-single-drum-version
- **Fact (Ableton forum, August 2025):** a beginner asks how to combine a drum VST (Nepheton) with Drum Rack and worries about CPU; the only answer points to multi-out buses. https://forum.ableton.com/viewtopic.php?p=1834644

**Assessment:** There is no single right answer, so Syd Drums should support both:

1. **Kit mode** (default): one instance plays all 6 channels, notes 36 to 41 by default, with an editable map and a GM preset (36/38/39/42/46/...). Optional 6 stereo channel outputs plus the main mix (7 stereo buses, well under Live's 32).
2. **Single-channel mode**: an instance plays one channel from any incoming note. This is what you load into each Drum Rack pad, so Push, choke groups, Extract Chain and per-pad sidechain all work the Live way.

### 3.4 MPE, poly aftertouch and per-note data

- **Fact (Live 12 manual, Editing MPE):** the Note Expression tab edits five dimensions per note: Pitch, Slide (per-note Y axis), Pressure (poly aftertouch/MPE pressure), Velocity and Release Velocity, for notes in any MIDI clip. "MPE data for MPE-enabled plug-ins can also be accessed and modulated in Live." MPE mode for a plug-in is set from the device title bar context menu. https://www.ableton.com/en/live-manual/12/editing-mpe/
- **Fact (Ableton developer docs):** "Plugins not in MPE mode receive all notes from the track hosting the plugin on channel 0." For non-MPE plug-ins, pressure arrives as poly pressure on channel 0, and slide and pitch bend are filtered out. In MPE mode, slide arrives as CC 74, pitch as per-note pitch bend, pressure as channel pressure on per-note channels. Detection: AU via `kAudioUnitProperty_SupportsMPE`, VST2 via `effCanDo("MPE")`, and for VST3 "the VST3 API doesn't include a way for plugins to report that they support MPE", so Live uses a hard-coded list; developers ask Ableton to be added. https://ableton.github.io/plugins/mpe-support-plugins
- **Fact:** Ableton's manual and developer pages do not mention VST3 Note Expression events. (Searched: https://www.ableton.com/en/live-manual/12/editing-mpe/ , https://ableton.github.io/plugins/mpe-support-plugins )

**Assessment:** The cheapest per-hit expression path in Live is poly aftertouch: it works for a VST3 that is not on Ableton's MPE list, you can draw it per note in the Note Expression tab, and Push 3 pads send it. Full MPE (slide and per-note pitch) on VST3 requires getting on Ableton's list. Do not build anything that depends on VST3 Note Expression for Live.

### 3.5 Live's own per-note tools (what not to duplicate)

- **Fact (Live 12 manual, 10.5.12 and 10.5.13):** Velocity Deviation picks velocities "randomly from within the specified range each time a note is played"; note probability (Chance) "determines the likelihood of a MIDI note being triggered", with Play All / Play One grouping; release velocity is supported "only by certain devices". https://www.ableton.com/en/live-manual/12/editing-midi/
- **Fact (same chapter, table of contents):** Transformation tools: Arpeggiate, Chop, Connect, Glissando, LFO, Ornament, Quantize, Recombine, Span, Strum, Time Warp, Velocity Shaper. Generators: Rhythm, Seed, Shape, Stacks, Euclidean.
- **Fact (Live 12 manual, Automation, 25.5):** automation shapes (sine, triangle, saw, square, ramps, ADSR) can be inserted on a time selection; "Show Automated Parameters Only" filters the chooser. https://www.ableton.com/en/live-manual/12/automation-and-editing-envelopes/

**Assessment:** Live already covers trigger probability, velocity randomization, Euclidean patterns, ratchet-like chops and velocity shaping. Syd Drums should not rebuild these. What Live cannot do is vary the *sound* per hit except through velocity, pressure or automation. Because many Syd Drums envelope depths follow velocity, Live's Velocity Deviation and Velocity Shaper already give per-hit sound variation for free. The plug-in should make that visible (show what velocity does to each parameter) and add sound-side variation that Live lacks (a per-channel "variation" amount on pitch, decay and noise colour per trigger).

---

## 4. Exposing about 220 parameters to the host

### 4.1 Rules from the plug-in APIs

- **Fact (VST3):** each parameter needs a unique 32-bit ID; "it is not allowed to change this assignment at any time"; values travel normalized 0.0 to 1.0; stepCount 0 means continuous, 1 a toggle; automation points arrive sorted per sample offset inside the block. https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Parameters+Automation/Index.html
- **Fact (VST3 ParameterInfo):** fields include `title` (e.g. "Volume"), `shortTitle` (e.g. "Vol"), `units`, `stepCount`, `unitId`; flags include kCanAutomate, kIsReadOnly, kIsList ("displayed as list in generic editor or automation editing"), kIsHidden, kIsProgramChange, kIsBypass. https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ParameterInfo.html
- **Fact (VST3 units):** parameters can be grouped in units via IUnitInfo; "Most things of interest in regard to units are GUI related." https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/VST+3+Units/Index.html
- **Fact (CLAP):** parameters carry a `module` path for grouping (example "Oscillators/Wavetable 1"), flags such as `CLAP_PARAM_IS_STEPPED`, `CLAP_PARAM_IS_MODULATABLE_PER_NOTE_ID`; the remote-controls extension groups parameters into pages of "up to 8 controls" organised by section for hardware controllers. https://github.com/free-audio/clap/blob/main/include/clap/ext/params.h , https://github.com/free-audio/clap/blob/main/include/clap/ext/remote-controls.h
- **Fact (Ableton developer docs):** calling performEdit for every parameter after a VST3 preset recall causes lag and CPU spikes in Live, because "Live needs time to react to `performEdit` calls in its parameter mapping system". Recommended: send the new values to the processor with a private IMessage and call `restartComponent(kParamValuesChanged)`. https://ableton.github.io/plugins/vst3-preset-recall-lag
- **Fact (forum search):** no evidence that Live shows VST3 unit grouping in its choosers; users have asked for a hierarchical parameter list. https://forum.ableton.com/viewtopic.php?p=759420

### 4.2 Naming and ordering

**Assessment (recommendations, no external source unless noted):**

- Put the channel first and keep it short: `1 Tone Pitch`, `1 Tone Decay`, `1 Noise Freq`, `2 Click Level`. Avoid the prefix `C1` because Live uses C1 as a note name; `Ch1` works but costs three characters on narrow displays.
- Fill `shortTitle` too (`1 TnPitch`). I could not confirm whether Live or Push uses it, so do not rely on it.
- Keep all channels in the same order, so parameter n of channel 2 is parameter n of channel 1 plus a fixed offset. That makes Configure work and .adg creation predictable.
- Order each channel as: 8 quick-page parameters first (for example Tone Pitch, Tone Decay, Noise Level, Noise Decay, Click Level, Distortion, Echo Send, Level), then the rest by section (Tone, Noise, Click, EQ, FX, mixer). This mirrors Ableton's DS devices, which fit in 8 controls, and Push's 8-encoder banks.
- Globals (master level, morph, macros, kit select) go first in the list, before channel 1.
- Reserve ID ranges per channel with gaps (for example 1000 to 1099 for channel 1) so new parameters can be added later without breaking automation.
- Use real units and display strings (Hz plus note name for pitch, ms for decay, dB for level). Kick 3's note-name tagging is the model.

### 4.3 Stepped versus continuous, smoothing

- **Fact:** Attack 3 update 3.0.1 made selector parameters (on/off, oscillator and filter types) automatable, which the reviewer reports as a welcome change. https://synthanatomy.com/2026/03/waldorf-attack-3-review-classic-drum-synthesizer-plugin-taken-to-2026.html
- **Fact (JUCE docs):** SmoothedValue exists for values "that need smoothing to avoid audio glitches", with linear and multiplicative smoothing. https://docs.juce.com/master/classSmoothedValue.html
- **Fact (JUCE forum):** smoothing a control is not enough if filter coefficients are still updated in coarse steps; interpolate coefficients too. https://forum.juce.com/t/dsp-noise-glitches-when-automating-frequency-via-slow-lfo/63949

**Assessment:**

- Make model selection, noise mode (envelope/LFO/clap), filter type, echo sync division and mutes automatable stepped parameters with correct stepCount and kIsList, so Live shows names and draws stepped lanes.
- Split continuous parameters into two kinds. Parameters that shape a hit (pitch, decays, envelope depths, click character) should be read at note-on by default, so a stepped automation lane changes the next hit cleanly instead of bending a hit already playing. Parameters that act on the running sound (filter cutoff, distortion, EQ, echo send/feedback, level, pan) need sample-accurate smoothing. Consider a per-channel "follow live" toggle for pitch and decay for people who want sweeps inside a hit.
- Use multiplicative smoothing for Hz and dB values.

### 4.4 What techno and electro producers automate

- **Fact (MusicRadar, 14 techno tips):** "automate the filter cutoff as it comes into tracks and during the breaks"; "automate the decay and release up before a break and bring them down for the drop". https://musicradar.com/news/14-techno-tips
- **Fact (Production Expert, hi-hat tips):** parameters that keep a hat line moving include "filter cutoff, volume, pan, pitch and envelope release time, and effects including delay, flanging and reverb"; it also recommends varying velocity on off-beat hats. https://www.production-expert.com/production-expert-1/6-killer-hi-hat-programmingnbsptipsnbspfor-musicnbspproducers?format=amp
- **Fact (Battalion review):** macro moves can be recorded as DAW automation for live playing. https://rekkerd.org/?p=272231

**Assessment:** The automation targets that matter most for Syd Drums are per-channel pitch, tone decay, noise decay, noise filter, distortion, echo send and feedback, level and mute, plus global morph and macros. That list matches the 8-parameter quick page.

### 4.5 Macros, morph and MIDI learn

- **Fact:** Live Racks offer up to 16 macros, randomize, and Macro Variations. https://www.ableton.com/en/live-manual/12/instrument-drum-and-effect-racks/
- **Fact:** Microtonic's Sound Morph morphs all channels at once; MusicRadar found Morph "underwhelming" in 2011. https://www.manualsdir.com/manuals/349731/sonic-charge-microtonic.html?page=8 , https://www.musicradar.com/reviews/tech/sonic-charge-microtonic-3-398862
- **Fact:** Attack 3 added MIDI learn with min/max ranges in 2026. https://synthanatomy.com/2026/03/waldorf-attack-3-review-classic-drum-synthesizer-plugin-taken-to-2026.html

**Assessment:** Offer 8 internal macros that act as modulation (each with several targets and depths), exposed as 8 host parameters. Do not implement macros by writing to other host parameters; the JUCE thread shows Live then drags the target parameters into Configure, and automating both the macro and its target fights. A morph between two kit snapshots (A and B) as one automatable parameter is worth having for build-ups, even if reviewers were lukewarm about Microtonic's version. Internal MIDI learn is low priority for Live users, who have Live's own MIDI map and Push.

### 4.6 Per-hit modulation from the DAW (parameter-lock style)

**Assessment:** Live has no per-note parameter locks for plug-ins. Three routes, in order of effort:

1. Step-shaped automation lanes on note-on-latched parameters (section 4.3). Because each Syd Drums channel is one voice, an automation step placed before a hit acts like a parameter lock on that hit. No extra work beyond latching.
2. Poly aftertouch as a per-note modulation source with an assignable destination per channel (for example decay or noise filter). Works in Live for a non-MPE VST3 (section 3.4), can be drawn per note in the Note Expression tab and played from Push 3 pads.
3. Full MPE (slide CC74 and per-note pitch) as extra sources. Needs Ableton's VST3 MPE list or the AU build.

---

## 5. Workflow features

### 5.1 Built-in sequencer or not

- **Fact:** Tekno and Attack 3 were both criticised for launching without one (sections 2.4 and 2.5); D16, Battalion and Bingo are praised for theirs; KVR user yhvh calls Axon 3's sequencer "kind of a gimmick". https://www.kvraudio.com/forum/viewtopic.php?t=628146&start=30
- **Fact:** Atlas 2's onboard sequencer is "fairly simple" and some KVR users rarely use it. https://www.soundonsound.com/reviews/algonaut-atlas-2

**Assessment:** For a Live 12 user, Live's clip editor with Chance, Velocity Deviation, MIDI Tools and Push's step sequencer already covers what a plug-in sequencer would add, and DAW sequencing keeps everything editable and automatable in one place. The trade-off is that the plug-in feels less like an instrument on its own, and reviewers in other DAWs will mark it down. Recommendation: no sequencer in version 1. Revisit later with a small pattern player plus MIDI drag-out if users of other hosts ask for it.

### 5.2 Randomize, variation, locks, A/B, undo

- **Fact:** DrumComputer random profiles per instrument type and "Make Kit" (section 2.3); Atlas pad lock (2.8); Battalion parameter locks (2.6); Tekno users asking for locks and per-pad humanize scope (2.4); Kick 3 undo/redo (2.9).

**Assessment:** Randomize per channel and per section (Tone, Noise, Click, FX) with a lock toggle on each channel and each section, plus an amount control (small nudge versus full re-roll). Randomize inside ranges that suit the channel's role so a kick stays a kick. Add undo/redo for all edits including randomize, and an A/B compare slot.

### 5.3 Presets

- **Fact:** Microtonic 3 saves individual drum sounds as well as kits (2.1); DrumComputer ships global and engine presets (2.3); Attack 3 users want next/previous arrows (2.5).

**Assessment:** Two preset levels: kit (all 6 channels plus globals) and channel (one channel, loadable into any slot). Next/previous arrows on both. Drag a channel preset onto a channel. Tags for role (kick, snare, hat, perc, tom, fx).

### 5.4 Visual feedback and meters

- **Fact:** Kick's pitch-tagged envelope breakpoints (2.9); Tekno's large decorative visualization criticised (2.4); XO criticised for lack of visual priority (2.8).

**Assessment:** Show small live drawings of each channel's tone pitch envelope, amplitude envelope and noise envelope that update while you turn knobs, and a trigger LED plus output meter per channel. Show the velocity-scaled range on velocity-driven knobs (a ring showing where the last hit landed). Nothing decorative.

### 5.5 Drag-out, CPU, latency

- **Fact:** MIDI drag-out is offered by Microtonic, D16, DrumComputer and Atlas (sections 2.1 to 2.8). CPU: XO ran 8 instances at about 20% on an older laptop (Attack Magazine); Microtonic's developer says idle voices cost almost nothing (Sonic Charge forum).

**Assessment:** Without a sequencer, MIDI drag-out has little use. Audio drag-out of a rendered one-shot per channel is more useful in Live (drop it into Drum Sampler or Simpler for further work) and is cheap to build. Report zero latency, avoid lookahead, and keep idle channels near zero CPU so six single-channel instances in a Drum Rack are fine.

---

## 6. What I could not verify

- Whether Live or Push uses the VST3 `shortTitle` field, and the exact character limits of Live's device panel and Push's display.
- Whether there is a current hard cap on plug-in parameters that Push can reach (only a 2017 user claim of 128).
- Official Ableton documentation of how plug-in parameter banks map to Push 3 (only user reports).
- Whether Live 12 shows VST3 parameter groups (units) anywhere (no evidence found that it does).
- Detailed 2023 to 2026 UI reviews for Arturia Spark, FXpansion Geist/Tremor, Audiorealism ADM, Kilohearts drum tools, Bitwig Polymer and Inphonik products. Tremor and Geist 2 appear only as name-checks in the 2026 KVR thread (one user says the FXpansion site is broken and downloads no longer work). I left them out rather than guess.
- The MusicTech 2026 kick plugin test (Kick 3 named best overall, per search snippets) returned HTTP 403, so it is not quoted.
- The Ableton help-centre articles (multi-out plug-ins, What's new in 12.4) returned HTTP 403; I used the manual, release notes and blog instead.

---

## 7. Recommendations for Syd Drums (prioritized)

All of this section is assessment, based on the facts above.

### Must have for version 1

1. **VST3 first** (AU as well if the user is on macOS). Skip VST2. CLAP only if other hosts matter later; Live will not load it.
2. **Stable, well-named host parameters.** Fixed IDs with gaps per channel, names like `1 Tone Pitch`, identical order per channel, globals first, quick-page parameters first within each channel. Stepped parameters (model, noise mode, sync divisions, mutes) automatable with list names.
3. **Two UI levels with no hidden layers.** A Kit page with 6 channel columns showing each channel's 8 quick-page controls, mute/solo, trigger LED and meter. A Channel page showing all ~35 parameters at once in Tone / Noise / Click / FX blocks, with live envelope drawings. Number keys 1 to 6 select channels; clicking a channel header auditions it (Alt for a full-velocity hit). This replaces the original one-dial, shift-button, 4-character display completely.
4. **Correct edit gestures.** Every knob drag sends begin/perform/end edit so Live creates its automation entry on first touch. Preset loads use the IMessage plus `restartComponent(kParamValuesChanged)` route, not 220 performEdit calls.
5. **Kit mode and single-channel mode.** Kit mode: notes 36 to 41 by default (C1 to F1 in Live), editable map, GM preset, optional 6 stereo channel outputs plus main. Single-channel mode for one-instance-per-pad use in a Drum Rack.
6. **Note-on latching** for hit-shaping parameters, smoothing for the rest. This makes step automation in Live act like per-hit parameter locks.
7. **Resizable, HiDPI window**, clear visual priority, nothing decorative.
8. **Kit and channel presets** with next/previous arrows, plus undo/redo and A/B.

### Should have soon after

9. **Ship Live presets (.adg)**: an Instrument Rack with Syd Drums in Kit mode, configured panel and 16 macros mapped; a Drum Rack with 6 pads, each holding a single-channel instance configured with that channel's quick page first. Built by hand in Live and stored in the repo.
10. **Randomize with locks and roles**: per channel and per section, lock toggles, amount control, role-aware ranges.
11. **Velocity visibility and per-hit variation**: show velocity ranges on knobs; per-channel variation amount (pitch, decay, noise colour) per trigger, which Live cannot do.
12. **Poly aftertouch as a modulation source** with one assignable destination per channel.
13. **8 internal macros and an A/B kit morph**, exposed as host parameters, implemented as modulation.

### Later or optional

14. Ask Ableton to add Syd Drums to its VST3 MPE list, then add slide and per-note pitch as sources.
15. Internal choke groups for Kit mode (Drum Rack chokes only work between pads).
16. Audio drag-out of a rendered one-shot per channel.
17. A small pattern player with MIDI drag-out, mainly for users of other hosts.
18. CLAP build with remote-control pages (8 per page) for Bitwig users.

### What not to build

- A full step sequencer with probability, ratchets or Euclidean patterns in version 1: Live 12 already does this.
- Host-parameter-writing macros (Configure clutter, automation conflicts).
- Dynamic "assign automation slot" schemes like D16's right-click enable: they make automation a two-step job, and Live 12.4 had to fix restoring automated parameter names, which suggests names should stay fixed.
