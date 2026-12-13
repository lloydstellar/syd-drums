# Presets

Syd Drums has three kit banks and a set of channel presets. FACTORY and TECHNO/ELECTRO are built in; USER holds the kits you store yourself (decision 11). The channel presets load one sound into one channel and are the starting points for building your own kits.

## Where the sounds come from

**FACTORY** holds the 200 programs of the Nord Drum 2 factory banks version 2.16, which Clavia DMI AB publishes for free on nordkeyboards.com (four bank files: Kits1, Kits2, Tuned and Fantasy). Thanks to Clavia for making them available.

**TECHNO/ELECTRO** holds kits from two of the free artist banks on the same site: the bank by Andreas Tilliander and the bank by Boska. Thanks to both for sharing their sounds. The table below says for every kit which artist bank it comes from. Only the sounds are used: Syd Drums has no patterns or sequences, the DAW plays it over MIDI (decision 4).

The original programs have no names, only bank and program numbers. Every kit got a name of our own and the banks have a new order, grouped by category. The names try to describe the sound; they don't refer to drum machines, other products or the artists. Each channel of a kit is named after its role (KICK, SNARE, HAT CL, TOM LO and so on), worked out by the script from the channel's settings, so a few may be off; a channel preset's channel carries the preset's name (decision 19).

The **channel presets** are single channels taken from the programs of both banks, grouped by type: kick, snare, clap, hats (including cymbals), toms and percussion. None of them uses the echo, because the echo tempo belongs to the kit and would change with whatever kit is loaded.

The **sound library** is the SOUNDS list of the preset browser: every channel preset plus every channel of every FACTORY and TECHNO/ELECTRO kit, so any single sound of any kit can be heard and loaded into one channel. A sound that occurs more than once (all stored values equal) is listed once. The list is grouped by role, the same role the script gives each kit channel (KICK, SNARE, CLAP, HAT, CYMBAL, TOM, RIM, PERC, BELL, ZAP, SHAKER, NOISE, FX); a sound from a kit is shown as its channel name and the kit, for example "KICK · PUNCHY STUDIO". The credits are those of the kit it comes from. Sounds taken from a kit keep their echo settings, so they echo at the tempo of the kit they are loaded into. The browser also lists the channels of the kits in your USER bank.

## What was changed

The sound settings are exactly those of the original programs. The only conversions are the ones every imported `.nd2p` program gets (parameters.md 7.3): channel 1's echo tempo becomes the kit's Echo Tempo, and the velocity curves are set to LIN, because the original programs don't store one. Like any kit, a preset doesn't touch the MIDI notes, outputs, mute and solo, Master Level, Echo Sync or Echo Division.

A check in the research repository compares every preset with the plugin's own import of the original bank files; all 327 match.

## Duplicates and what was left out

The factory banks contain five pairs of identical programs. FACTORY keeps all 200 programs, so these appear twice, the second one with "2" after its name: ROCK ROOM KIT (Kits1 31, Kits2 39), DARK RESONANCE (Kits2 46, Fantasy 32), HIGH FM BELLS (Tuned 5 and 41), GLASS BELLS (Tuned 24 and 45) and GRIT FM DROPS (Tuned 26 and 37). A few more pairs differ in one or two values only, for example LASER TOMS and LASER TOMS ECHO (Kits2 37, Fantasy 30), and CHOKED NOISE and NOISE LAYERS (Fantasy 49 and 50, which differ only in the mute group).

The Tilliander bank has 40 programs. Programs 31 to 44 repeat programs 1 to 14: thirteen are exact copies and program 32 differs from program 2 in one pan setting. TECHNO/ELECTRO leaves those 14 out. Program 45 is a variant of program 15 with 13 changed values and is included as BUZZ GRIND WIDE. All 50 Boska programs are included. TECHNO/ELECTRO therefore has 76 kits.

## Files

The banks are JSON files in `src/plugin/presets/`, in the same format as a slot of the USER bank (`src/plugin/Kit.cpp`): a name, a category, the echo tempo and six channels, each with its channel name and the parameter keys of parameters.md 5.2. `factory.json` is FACTORY, `techno-electro.json` is TECHNO/ELECTRO, `channels.json` holds the channel presets and `sounds.json` the sound library. The sound library stores no sound values, only where each sound occurs (a channel preset, or a bank, kit and channel); the plugin takes the first place it has, so removing a bank file also removes its sounds from the list. A script in the research repository generates them, together with the tables below, from the decoded original banks; don't edit them by hand.

Each bank is a separate file that names itself and its place in the list. To remove a bank from the plugins, delete its file and its line in `juce_add_binary_data` in `CMakeLists.txt`; no code needs to change.

Program numbers below count from 1, so program 1 is the entry `Program 000.nd2p` in the bank file.

Nord and Nord Drum are names of Clavia DMI AB. Syd Drums is not affiliated with Clavia, Andreas Tilliander or Boska.

## FACTORY

<!-- BEGIN GENERATED factory -->
| # | Name | Category | Original bank file | Program |
|---|---|---|---|---|
| 1 | PUNCHY STUDIO | Acoustic | Factory Bank 1 - Kits1 v2.16 | 2 |
| 2 | LOW END STUDIO | Acoustic | Factory Bank 1 - Kits1 v2.16 | 3 |
| 3 | SESSION KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 8 |
| 4 | LIVE ROOM KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 10 |
| 5 | ARENA TOMS | Acoustic | Factory Bank 1 - Kits1 v2.16 | 11 |
| 6 | TIGHT JAZZ KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 16 |
| 7 | DAMPED KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 17 |
| 8 | LOOSE ROCK KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 23 |
| 9 | ZAP SNARE KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 26 |
| 10 | DRY TIGHT KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 28 |
| 11 | ROCK ROOM KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 31 |
| 12 | OLD WOOD KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 46 |
| 13 | SMALL CLUB KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 47 |
| 14 | FAT SKIN KIT | Acoustic | Factory Bank 1 - Kits1 v2.16 | 50 |
| 15 | HYBRID STUDIO | Acoustic | Factory Bank 2 - Kits2 v2.16 | 1 |
| 16 | TIGHT POP KIT | Acoustic | Factory Bank 2 - Kits2 v2.16 | 3 |
| 17 | BRIGHT POP KIT | Acoustic | Factory Bank 2 - Kits2 v2.16 | 4 |
| 18 | DEEP TOM KIT | Acoustic | Factory Bank 2 - Kits2 v2.16 | 18 |
| 19 | FM KICK STUDIO | Acoustic | Factory Bank 2 - Kits2 v2.16 | 19 |
| 20 | CLASSIC STUDIO | Acoustic | Factory Bank 2 - Kits2 v2.16 | 20 |
| 21 | SOFT ROCK KIT | Acoustic | Factory Bank 2 - Kits2 v2.16 | 23 |
| 22 | FUSION KIT | Acoustic | Factory Bank 2 - Kits2 v2.16 | 27 |
| 23 | ROCK AND ZAP | Acoustic | Factory Bank 2 - Kits2 v2.16 | 28 |
| 24 | ROCK ROOM KIT 2 | Acoustic | Factory Bank 2 - Kits2 v2.16 | 39 |
| 25 | SMOKY ROOM KIT | Acoustic | Factory Bank 4 - Fantasy v2.16 | 25 |
| 26 | TRIANGLE TOMS | Electronic | Factory Bank 1 - Kits1 v2.16 | 1 |
| 27 | DRIVEN SINE KIT | Electronic | Factory Bank 1 - Kits1 v2.16 | 4 |
| 28 | LONG SINE BOOM | Electronic | Factory Bank 1 - Kits1 v2.16 | 5 |
| 29 | CLASSIC SINE KIT | Electronic | Factory Bank 1 - Kits1 v2.16 | 6 |
| 30 | SAWTOOTH KIT | Electronic | Factory Bank 1 - Kits1 v2.16 | 13 |
| 31 | HOLLOW TOMS | Electronic | Factory Bank 1 - Kits1 v2.16 | 15 |
| 32 | ROUND TOMS | Electronic | Factory Bank 1 - Kits1 v2.16 | 22 |
| 33 | SINE AND SUB | Electronic | Factory Bank 1 - Kits1 v2.16 | 24 |
| 34 | CRUNCH SNARE KIT | Electronic | Factory Bank 1 - Kits1 v2.16 | 25 |
| 35 | MICRO CLICK KIT | Electronic | Factory Bank 1 - Kits1 v2.16 | 27 |
| 36 | DEEP SINE ECHO | Electronic | Factory Bank 1 - Kits1 v2.16 | 30 |
| 37 | BOOM AND ZAP | Electronic | Factory Bank 1 - Kits1 v2.16 | 34 |
| 38 | LONG TAIL KIT | Electronic | Factory Bank 1 - Kits1 v2.16 | 35 |
| 39 | DEEP DROP KIT | Electronic | Factory Bank 1 - Kits1 v2.16 | 36 |
| 40 | SQUARE WAVE KIT | Electronic | Factory Bank 1 - Kits1 v2.16 | 43 |
| 41 | BUZZ HAT KIT | Electronic | Factory Bank 1 - Kits1 v2.16 | 45 |
| 42 | TRIANGLE GRIT | Electronic | Factory Bank 1 - Kits1 v2.16 | 48 |
| 43 | SWOOP TOMS | Electronic | Factory Bank 1 - Kits1 v2.16 | 49 |
| 44 | SNARE PICKS | Electronic | Factory Bank 2 - Kits2 v2.16 | 2 |
| 45 | SNAP AND CRACK | Electronic | Factory Bank 2 - Kits2 v2.16 | 5 |
| 46 | LONG CLAP KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 6 |
| 47 | FM CYMBAL KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 7 |
| 48 | SINE TOM CLAP | Electronic | Factory Bank 2 - Kits2 v2.16 | 8 |
| 49 | KICK SELECTION | Electronic | Factory Bank 2 - Kits2 v2.16 | 9 |
| 50 | WOBBLE HAT KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 10 |
| 51 | CLAP SELECTION | Electronic | Factory Bank 2 - Kits2 v2.16 | 11 |
| 52 | METAL CLAP KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 12 |
| 53 | CLAP AND KICKS | Electronic | Factory Bank 2 - Kits2 v2.16 | 14 |
| 54 | BLIP KICK KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 15 |
| 55 | SUB BOTTOM KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 16 |
| 56 | LO-FI SQUARE KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 21 |
| 57 | TICK TOM KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 22 |
| 58 | FM TOM KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 26 |
| 59 | LONG CLAP FM | Electronic | Factory Bank 2 - Kits2 v2.16 | 30 |
| 60 | FM CLAP KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 35 |
| 61 | LASER TOMS | Electronic | Factory Bank 2 - Kits2 v2.16 | 37 |
| 62 | SOFT CLAP KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 43 |
| 63 | SINE PUNCH KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 45 |
| 64 | SHORT TAIL KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 47 |
| 65 | DUB ECHO KIT | Electronic | Factory Bank 2 - Kits2 v2.16 | 48 |
| 66 | DEEP DROP CLAP | Electronic | Factory Bank 2 - Kits2 v2.16 | 49 |
| 67 | PURE FM KIT | Electronic | Factory Bank 4 - Fantasy v2.16 | 8 |
| 68 | FM CLAP RACK | Electronic | Factory Bank 4 - Fantasy v2.16 | 9 |
| 69 | TICK HAT KIT | Electronic | Factory Bank 4 - Fantasy v2.16 | 14 |
| 70 | OCTAVE KIT | Electronic | Factory Bank 4 - Fantasy v2.16 | 16 |
| 71 | LAZY TAIL KIT | Electronic | Factory Bank 4 - Fantasy v2.16 | 22 |
| 72 | TRIANGLE BOOM | Electronic | Factory Bank 4 - Fantasy v2.16 | 26 |
| 73 | LASER TOMS ECHO | Electronic | Factory Bank 4 - Fantasy v2.16 | 30 |
| 74 | FM TOMS HOT | Electronic | Factory Bank 4 - Fantasy v2.16 | 36 |
| 75 | SMOKY ROOM SINE | Electronic | Factory Bank 4 - Fantasy v2.16 | 47 |
| 76 | RATTLE MACHINE | Industrial | Factory Bank 1 - Kits1 v2.16 | 9 |
| 77 | BITCRUSH CLANK | Industrial | Factory Bank 1 - Kits1 v2.16 | 18 |
| 78 | DISTORTED CLAPS | Industrial | Factory Bank 1 - Kits1 v2.16 | 32 |
| 79 | FM CRUNCH KIT | Industrial | Factory Bank 1 - Kits1 v2.16 | 37 |
| 80 | SMASHED ROCK | Industrial | Factory Bank 1 - Kits1 v2.16 | 38 |
| 81 | SCRAP PLATE KIT | Industrial | Factory Bank 1 - Kits1 v2.16 | 39 |
| 82 | GRIT AND ECHO | Industrial | Factory Bank 1 - Kits1 v2.16 | 40 |
| 83 | CRUSHED TOMS | Industrial | Factory Bank 1 - Kits1 v2.16 | 41 |
| 84 | NOISE BURST KIT | Industrial | Factory Bank 1 - Kits1 v2.16 | 44 |
| 85 | CRUNCH ECHO CLAP | Industrial | Factory Bank 2 - Kits2 v2.16 | 13 |
| 86 | BROKEN ECHO CLAP | Industrial | Factory Bank 2 - Kits2 v2.16 | 17 |
| 87 | DRY DIRT KIT | Industrial | Factory Bank 2 - Kits2 v2.16 | 25 |
| 88 | HOLLOW DRIVE KIT | Industrial | Factory Bank 2 - Kits2 v2.16 | 31 |
| 89 | DRIVEN METAL KIT | Industrial | Factory Bank 2 - Kits2 v2.16 | 32 |
| 90 | FM ECHO DIRT | Industrial | Factory Bank 2 - Kits2 v2.16 | 33 |
| 91 | FM SCREECH KIT | Industrial | Factory Bank 2 - Kits2 v2.16 | 34 |
| 92 | DIRTY ROCK KIT | Industrial | Factory Bank 2 - Kits2 v2.16 | 36 |
| 93 | DISTORTED SQUARE | Industrial | Factory Bank 2 - Kits2 v2.16 | 40 |
| 94 | BUZZ RATTLE KIT | Industrial | Factory Bank 2 - Kits2 v2.16 | 41 |
| 95 | FM HAMMER KIT | Industrial | Factory Bank 2 - Kits2 v2.16 | 42 |
| 96 | BITCRUSH FM | Industrial | Factory Bank 2 - Kits2 v2.16 | 44 |
| 97 | FM ZAP KIT | Industrial | Factory Bank 2 - Kits2 v2.16 | 50 |
| 98 | FM JUNKYARD | Industrial | Factory Bank 4 - Fantasy v2.16 | 21 |
| 99 | IRON KIT | Industrial | Factory Bank 4 - Fantasy v2.16 | 33 |
| 100 | LASER SNARE KIT | Industrial | Factory Bank 4 - Fantasy v2.16 | 34 |
| 101 | GRINDER | Industrial | Factory Bank 4 - Fantasy v2.16 | 39 |
| 102 | DOOM DRUMS | Industrial | Factory Bank 4 - Fantasy v2.16 | 40 |
| 103 | BUZZSAW HATS | Industrial | Factory Bank 4 - Fantasy v2.16 | 42 |
| 104 | GRIMY DUB KIT | Industrial | Factory Bank 4 - Fantasy v2.16 | 48 |
| 105 | PLATE METAL KIT | Percussion | Factory Bank 1 - Kits1 v2.16 | 7 |
| 106 | CHIME KIT | Percussion | Factory Bank 1 - Kits1 v2.16 | 12 |
| 107 | BLIP PERCUSSION | Percussion | Factory Bank 1 - Kits1 v2.16 | 14 |
| 108 | WOOD KNOCK KIT | Percussion | Factory Bank 1 - Kits1 v2.16 | 20 |
| 109 | SHAKER AND PING | Percussion | Factory Bank 1 - Kits1 v2.16 | 29 |
| 110 | RATTLE SNARES | Percussion | Factory Bank 1 - Kits1 v2.16 | 33 |
| 111 | CLAP AND CLANK | Percussion | Factory Bank 1 - Kits1 v2.16 | 42 |
| 112 | ECHO PING KIT | Percussion | Factory Bank 2 - Kits2 v2.16 | 24 |
| 113 | FM HAT KIT | Percussion | Factory Bank 2 - Kits2 v2.16 | 29 |
| 114 | METAL CLAP ECHO | Percussion | Factory Bank 2 - Kits2 v2.16 | 38 |
| 115 | RINGING PLATES | Percussion | Factory Bank 4 - Fantasy v2.16 | 17 |
| 116 | TICK AND PING | Percussion | Factory Bank 4 - Fantasy v2.16 | 37 |
| 117 | HOLLOW KNOCKS | Percussion | Factory Bank 4 - Fantasy v2.16 | 38 |
| 118 | DROPPING TOMS | Effects | Factory Bank 1 - Kits1 v2.16 | 19 |
| 119 | PITCH WARP KIT | Effects | Factory Bank 1 - Kits1 v2.16 | 21 |
| 120 | DARK RESONANCE | Effects | Factory Bank 2 - Kits2 v2.16 | 46 |
| 121 | MACHINE GLITCH | Effects | Factory Bank 4 - Fantasy v2.16 | 1 |
| 122 | FM STORM | Effects | Factory Bank 4 - Fantasy v2.16 | 2 |
| 123 | METAL SHARDS | Effects | Factory Bank 4 - Fantasy v2.16 | 3 |
| 124 | HOLLOW FM HALL | Effects | Factory Bank 4 - Fantasy v2.16 | 4 |
| 125 | SIZZLE FIELD | Effects | Factory Bank 4 - Fantasy v2.16 | 5 |
| 126 | DOWNFALL | Effects | Factory Bank 4 - Fantasy v2.16 | 6 |
| 127 | DISTANT THUNDER | Effects | Factory Bank 4 - Fantasy v2.16 | 7 |
| 128 | OPEN HAT WASH | Effects | Factory Bank 4 - Fantasy v2.16 | 10 |
| 129 | MOTOR DRONES | Effects | Factory Bank 4 - Fantasy v2.16 | 11 |
| 130 | GROWL TOMS | Effects | Factory Bank 4 - Fantasy v2.16 | 12 |
| 131 | STEAM VENTS | Effects | Factory Bank 4 - Fantasy v2.16 | 13 |
| 132 | SAW SWEEPS | Effects | Factory Bank 4 - Fantasy v2.16 | 15 |
| 133 | WOBBLE KIT | Effects | Factory Bank 4 - Fantasy v2.16 | 18 |
| 134 | MISTY TOMS | Effects | Factory Bank 4 - Fantasy v2.16 | 19 |
| 135 | CRACKLE KIT | Effects | Factory Bank 4 - Fantasy v2.16 | 20 |
| 136 | SPACE DEBRIS | Effects | Factory Bank 4 - Fantasy v2.16 | 23 |
| 137 | ECHO CAVE | Effects | Factory Bank 4 - Fantasy v2.16 | 24 |
| 138 | BUZZING TOMS | Effects | Factory Bank 4 - Fantasy v2.16 | 27 |
| 139 | CLANGING HALL | Effects | Factory Bank 4 - Fantasy v2.16 | 28 |
| 140 | WATER DROPS | Effects | Factory Bank 4 - Fantasy v2.16 | 29 |
| 141 | ROBOT CHATTER | Effects | Factory Bank 4 - Fantasy v2.16 | 31 |
| 142 | DARK RESONANCE 2 | Effects | Factory Bank 4 - Fantasy v2.16 | 32 |
| 143 | ZAP TOM KIT | Effects | Factory Bank 4 - Fantasy v2.16 | 35 |
| 144 | CYMBAL HAZE | Effects | Factory Bank 4 - Fantasy v2.16 | 41 |
| 145 | ECHO SHAKERS | Effects | Factory Bank 4 - Fantasy v2.16 | 43 |
| 146 | CYMBAL TREMOLO | Effects | Factory Bank 4 - Fantasy v2.16 | 44 |
| 147 | MOANING TOMS | Effects | Factory Bank 4 - Fantasy v2.16 | 45 |
| 148 | PULSING METAL | Effects | Factory Bank 4 - Fantasy v2.16 | 46 |
| 149 | CHOKED NOISE | Effects | Factory Bank 4 - Fantasy v2.16 | 49 |
| 150 | NOISE LAYERS | Effects | Factory Bank 4 - Fantasy v2.16 | 50 |
| 151 | MALLET HITS | Tuned | Factory Bank 3 - Tuned v2.16 | 1 |
| 152 | WHOLE TONE BARS | Tuned | Factory Bank 3 - Tuned v2.16 | 2 |
| 153 | LOG DRUMS | Tuned | Factory Bank 3 - Tuned v2.16 | 3 |
| 154 | LASER TOM SCALE | Tuned | Factory Bank 3 - Tuned v2.16 | 4 |
| 155 | HIGH FM BELLS | Tuned | Factory Bank 3 - Tuned v2.16 | 5 |
| 156 | FM PLUCK STEPS | Tuned | Factory Bank 3 - Tuned v2.16 | 6 |
| 157 | HIGH SKIN STEPS | Tuned | Factory Bank 3 - Tuned v2.16 | 7 |
| 158 | FALLING BARS | Tuned | Factory Bank 3 - Tuned v2.16 | 8 |
| 159 | SHORT PLINKS | Tuned | Factory Bank 3 - Tuned v2.16 | 9 |
| 160 | DEEP PLATES | Tuned | Factory Bank 3 - Tuned v2.16 | 10 |
| 161 | TUNED CLAPS | Tuned | Factory Bank 3 - Tuned v2.16 | 11 |
| 162 | SINKING GONGS | Tuned | Factory Bank 3 - Tuned v2.16 | 12 |
| 163 | LONG CHIMES | Tuned | Factory Bank 3 - Tuned v2.16 | 13 |
| 164 | LOW MARIMBA | Tuned | Factory Bank 3 - Tuned v2.16 | 14 |
| 165 | BUZZY TOM SCALE | Tuned | Factory Bank 3 - Tuned v2.16 | 15 |
| 166 | SHORT LOW BARS | Tuned | Factory Bank 3 - Tuned v2.16 | 16 |
| 167 | HAND DRUM SCALE | Tuned | Factory Bank 3 - Tuned v2.16 | 17 |
| 168 | FM MALLETS | Tuned | Factory Bank 3 - Tuned v2.16 | 18 |
| 169 | BREATHY FM | Tuned | Factory Bank 3 - Tuned v2.16 | 19 |
| 170 | SHIMMER BELLS | Tuned | Factory Bank 3 - Tuned v2.16 | 20 |
| 171 | CRUSHED BELLS | Tuned | Factory Bank 3 - Tuned v2.16 | 21 |
| 172 | DRIVEN FM PLUCK | Tuned | Factory Bank 3 - Tuned v2.16 | 22 |
| 173 | SOFT FM KEYS | Tuned | Factory Bank 3 - Tuned v2.16 | 23 |
| 174 | GLASS BELLS | Tuned | Factory Bank 3 - Tuned v2.16 | 24 |
| 175 | AIRY BELLS | Tuned | Factory Bank 3 - Tuned v2.16 | 25 |
| 176 | GRIT FM DROPS | Tuned | Factory Bank 3 - Tuned v2.16 | 26 |
| 177 | FM SPARKS | Tuned | Factory Bank 3 - Tuned v2.16 | 27 |
| 178 | LOW FM WASH | Tuned | Factory Bank 3 - Tuned v2.16 | 28 |
| 179 | METAL FM BELLS | Tuned | Factory Bank 3 - Tuned v2.16 | 29 |
| 180 | TINY FM PINGS | Tuned | Factory Bank 3 - Tuned v2.16 | 30 |
| 181 | WASHED CHIMES | Tuned | Factory Bank 3 - Tuned v2.16 | 31 |
| 182 | MELODIC TOMS | Tuned | Factory Bank 3 - Tuned v2.16 | 32 |
| 183 | ROUND FM PLUCK | Tuned | Factory Bank 3 - Tuned v2.16 | 33 |
| 184 | ECHO FM BELLS | Tuned | Factory Bank 3 - Tuned v2.16 | 34 |
| 185 | FM CHIRPS | Tuned | Factory Bank 3 - Tuned v2.16 | 35 |
| 186 | GRITTY FM BLIPS | Tuned | Factory Bank 3 - Tuned v2.16 | 36 |
| 187 | GRIT FM DROPS 2 | Tuned | Factory Bank 3 - Tuned v2.16 | 37 |
| 188 | MUFFLED FM | Tuned | Factory Bank 3 - Tuned v2.16 | 38 |
| 189 | WARM FM BELLS | Tuned | Factory Bank 3 - Tuned v2.16 | 39 |
| 190 | DEEP FM BELLS | Tuned | Factory Bank 3 - Tuned v2.16 | 40 |
| 191 | HIGH FM BELLS 2 | Tuned | Factory Bank 3 - Tuned v2.16 | 41 |
| 192 | FM BLIP STEPS | Tuned | Factory Bank 3 - Tuned v2.16 | 42 |
| 193 | ECHO FM PINGS | Tuned | Factory Bank 3 - Tuned v2.16 | 43 |
| 194 | FM KNOCKS | Tuned | Factory Bank 3 - Tuned v2.16 | 44 |
| 195 | GLASS BELLS 2 | Tuned | Factory Bank 3 - Tuned v2.16 | 45 |
| 196 | BRIGHT FM PLUCK | Tuned | Factory Bank 3 - Tuned v2.16 | 46 |
| 197 | STACKED CHIMES | Tuned | Factory Bank 3 - Tuned v2.16 | 47 |
| 198 | OCTAVE CHIMES | Tuned | Factory Bank 3 - Tuned v2.16 | 48 |
| 199 | FALLING FM TOMS | Tuned | Factory Bank 3 - Tuned v2.16 | 49 |
| 200 | SINE BLIP SCALE | Tuned | Factory Bank 3 - Tuned v2.16 | 50 |
<!-- END GENERATED factory -->

## TECHNO/ELECTRO

<!-- BEGIN GENERATED techno-electro -->
| # | Name | Category | Artist | Artist bank file | Program |
|---|---|---|---|---|---|
| 1 | BENT SINE KIT | Clean | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 1 |
| 2 | DEEP ECHO SNARE | Clean | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 7 |
| 3 | ECHO SNARE RACK | Clean | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 8 |
| 4 | CLEAN ANALOG KIT | Clean | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 20 |
| 5 | ANALOG TOMS | Clean | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 21 |
| 6 | SWEEP KICKS | Clean | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 22 |
| 7 | ANALOG CLAP KIT | Clean | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 23 |
| 8 | ANALOG CLAP LONG | Clean | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 24 |
| 9 | WARM SKINS | Clean | Boska | Nord Drum 2 Boska Bank | 1 |
| 10 | MINIMAL SKINS | Clean | Boska | Nord Drum 2 Boska Bank | 6 |
| 11 | ANALOG SNAP KIT | Clean | Boska | Nord Drum 2 Boska Bank | 10 |
| 12 | SPARSE KIT | Clean | Boska | Nord Drum 2 Boska Bank | 11 |
| 13 | LO-FI CLANG | Clean | Boska | Nord Drum 2 Boska Bank | 14 |
| 14 | OPEN SKINS | Clean | Boska | Nord Drum 2 Boska Bank | 32 |
| 15 | HOLLOW BELL KIT | Clean | Boska | Nord Drum 2 Boska Bank | 43 |
| 16 | SINE DRIVE BOOM | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 2 |
| 17 | TWIN KICK RING | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 3 |
| 18 | GRITTY SNARES | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 4 |
| 19 | BITCRUSH SKINS | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 5 |
| 20 | LONG SINE CLAP | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 6 |
| 21 | RING TOM ECHO | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 9 |
| 22 | CRACKLE ECHO | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 10 |
| 23 | DIRTY CLAP STACK | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 11 |
| 24 | DEEP BEND CLAP | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 12 |
| 25 | RING DRIVE KIT | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 13 |
| 26 | CRACKLE CYMBAL | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 14 |
| 27 | BUZZ GRIND KIT | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 15 |
| 28 | CLAP CYMBALS | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 16 |
| 29 | FM CLAP GRIT | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 17 |
| 30 | BUZZ GRIND WIDE | Distorted | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 45 |
| 31 | RING BOOM | Distorted | Boska | Nord Drum 2 Boska Bank | 2 |
| 32 | GRIT SNARE KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 3 |
| 33 | RING CLAP | Distorted | Boska | Nord Drum 2 Boska Bank | 4 |
| 34 | SCREAMING METAL | Distorted | Boska | Nord Drum 2 Boska Bank | 5 |
| 35 | FM CLAP DRIVE | Distorted | Boska | Nord Drum 2 Boska Bank | 7 |
| 36 | DOUBLE CLAP | Distorted | Boska | Nord Drum 2 Boska Bank | 8 |
| 37 | DIVE BOMB KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 13 |
| 38 | DIRTY HALL | Distorted | Boska | Nord Drum 2 Boska Bank | 15 |
| 39 | BITCRUSH ANALOG | Distorted | Boska | Nord Drum 2 Boska Bank | 16 |
| 40 | CRUSHED CLAP | Distorted | Boska | Nord Drum 2 Boska Bank | 17 |
| 41 | DRIVEN SKINS | Distorted | Boska | Nord Drum 2 Boska Bank | 18 |
| 42 | RINGING KICKS | Distorted | Boska | Nord Drum 2 Boska Bank | 20 |
| 43 | BOOMING SKINS | Distorted | Boska | Nord Drum 2 Boska Bank | 21 |
| 44 | ANALOG BLIPS | Distorted | Boska | Nord Drum 2 Boska Bank | 23 |
| 45 | WAREHOUSE KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 25 |
| 46 | RUMBLE CLAP | Distorted | Boska | Nord Drum 2 Boska Bank | 26 |
| 47 | FOG CLAP | Distorted | Boska | Nord Drum 2 Boska Bank | 27 |
| 48 | STOMP AND CLANG | Distorted | Boska | Nord Drum 2 Boska Bank | 30 |
| 49 | SAW CRUSH KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 31 |
| 50 | CLANG ANALOG KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 33 |
| 51 | NOISE CLAP KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 34 |
| 52 | SCREECH CLAP | Distorted | Boska | Nord Drum 2 Boska Bank | 35 |
| 53 | PLATE CLANG | Distorted | Boska | Nord Drum 2 Boska Bank | 36 |
| 54 | BRUTAL CLAP | Distorted | Boska | Nord Drum 2 Boska Bank | 38 |
| 55 | PULSE WAVE KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 40 |
| 56 | METAL TOMS | Distorted | Boska | Nord Drum 2 Boska Bank | 41 |
| 57 | BOOMING KNOCKS | Distorted | Boska | Nord Drum 2 Boska Bank | 42 |
| 58 | CLICK ECHO KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 44 |
| 59 | HEAVY BOOM KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 45 |
| 60 | LONG CLAP HALL | Distorted | Boska | Nord Drum 2 Boska Bank | 46 |
| 61 | KICK TRIO | Distorted | Boska | Nord Drum 2 Boska Bank | 48 |
| 62 | PULSE ZAP KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 49 |
| 63 | DIVE KICK KIT | Distorted | Boska | Nord Drum 2 Boska Bank | 50 |
| 64 | DIRTY FM BASS | Tuned | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 18 |
| 65 | FM SNARE SCALE | Tuned | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 19 |
| 66 | DEEP SKIN STEPS | Tuned | Andreas Tilliander | Nord Drum 2 Tilliander Bank | 25 |
| 67 | WOOD BAR STEPS | Tuned | Boska | Nord Drum 2 Boska Bank | 9 |
| 68 | SQUARE SUB ECHO | Tuned | Boska | Nord Drum 2 Boska Bank | 12 |
| 69 | DUB FM STABS | Tuned | Boska | Nord Drum 2 Boska Bank | 19 |
| 70 | TRIANGLE BLEEPS | Tuned | Boska | Nord Drum 2 Boska Bank | 22 |
| 71 | SAW STABS | Tuned | Boska | Nord Drum 2 Boska Bank | 24 |
| 72 | RING CHIMES | Tuned | Boska | Nord Drum 2 Boska Bank | 28 |
| 73 | RING BELLS | Tuned | Boska | Nord Drum 2 Boska Bank | 37 |
| 74 | SQUARE BASS | Tuned | Boska | Nord Drum 2 Boska Bank | 47 |
| 75 | RING DRONES | Effects | Boska | Nord Drum 2 Boska Bank | 29 |
| 76 | SIREN NOISE | Effects | Boska | Nord Drum 2 Boska Bank | 39 |
<!-- END GENERATED techno-electro -->

## Channel presets

<!-- BEGIN GENERATED channels -->
| Name | Type | Bank file | Program | Channel |
|---|---|---|---|---|
| DEEP DROP KICK | Kick | Factory Bank 1 - Kits1 v2.16 | 36 | 1 |
| LONG SINE KICK | Kick | Nord Drum 2 Tilliander Bank | 2 | 1 |
| TIGHT SKIN KICK | Kick | Factory Bank 1 - Kits1 v2.16 | 2 | 1 |
| SUB SWEEP KICK | Kick | Factory Bank 2 - Kits2 v2.16 | 16 | 1 |
| CLICK KICK | Kick | Factory Bank 1 - Kits1 v2.16 | 27 | 1 |
| FM GRIT KICK | Kick | Factory Bank 1 - Kits1 v2.16 | 37 | 1 |
| DRIVEN KICK | Kick | Nord Drum 2 Boska Bank | 26 | 1 |
| DISTORTED KICK | Kick | Factory Bank 1 - Kits1 v2.16 | 32 | 1 |
| STUDIO SNARE | Snare | Factory Bank 1 - Kits1 v2.16 | 2 | 2 |
| TIGHT SNARE | Snare | Factory Bank 2 - Kits2 v2.16 | 3 | 2 |
| NOISE SNARE | Snare | Factory Bank 1 - Kits1 v2.16 | 6 | 2 |
| SAW SNARE | Snare | Factory Bank 1 - Kits1 v2.16 | 13 | 2 |
| CRACK SNARE | Snare | Nord Drum 2 Boska Bank | 8 | 2 |
| DRIVEN SNARE | Snare | Factory Bank 1 - Kits1 v2.16 | 4 | 2 |
| GRITTY SNARE | Snare | Nord Drum 2 Tilliander Bank | 9 | 2 |
| ZAP SNARE | Snare | Factory Bank 1 - Kits1 v2.16 | 26 | 2 |
| BRIGHT CLAP | Clap | Factory Bank 2 - Kits2 v2.16 | 6 | 2 |
| SOFT CLAP | Clap | Factory Bank 2 - Kits2 v2.16 | 43 | 6 |
| SHORT CLAP | Clap | Factory Bank 2 - Kits2 v2.16 | 11 | 3 |
| ROOM CLAP | Clap | Factory Bank 2 - Kits2 v2.16 | 8 | 2 |
| LONG CLAP | Clap | Factory Bank 1 - Kits1 v2.16 | 32 | 6 |
| RING CLAP | Clap | Nord Drum 2 Boska Bank | 8 | 3 |
| DRIVEN CLAP | Clap | Factory Bank 1 - Kits1 v2.16 | 5 | 6 |
| DIRTY CLAP | Clap | Nord Drum 2 Tilliander Bank | 11 | 2 |
| TICK HAT | Hats | Factory Bank 1 - Kits1 v2.16 | 3 | 3 |
| CLOSED HAT | Hats | Factory Bank 1 - Kits1 v2.16 | 15 | 3 |
| NOISE HAT | Hats | Nord Drum 2 Boska Bank | 23 | 3 |
| BUZZ HAT | Hats | Factory Bank 1 - Kits1 v2.16 | 45 | 4 |
| SIZZLE HAT | Hats | Factory Bank 1 - Kits1 v2.16 | 16 | 3 |
| METAL OPEN HAT | Hats | Factory Bank 1 - Kits1 v2.16 | 6 | 3 |
| LONG OPEN HAT | Hats | Factory Bank 1 - Kits1 v2.16 | 23 | 3 |
| FM CYMBAL | Hats | Factory Bank 2 - Kits2 v2.16 | 7 | 3 |
| CRASH | Hats | Factory Bank 1 - Kits1 v2.16 | 4 | 6 |
| RIDE | Hats | Factory Bank 1 - Kits1 v2.16 | 12 | 6 |
| SKIN TOM HIGH | Toms | Factory Bank 1 - Kits1 v2.16 | 2 | 4 |
| SKIN TOM MID | Toms | Factory Bank 1 - Kits1 v2.16 | 2 | 5 |
| SKIN TOM LOW | Toms | Factory Bank 1 - Kits1 v2.16 | 2 | 6 |
| BOOM TOM | Toms | Factory Bank 3 - Tuned v2.16 | 32 | 2 |
| SINE TOM | Toms | Factory Bank 1 - Kits1 v2.16 | 6 | 4 |
| TRIANGLE TOM | Toms | Factory Bank 1 - Kits1 v2.16 | 48 | 4 |
| HOLLOW TOM | Toms | Factory Bank 1 - Kits1 v2.16 | 15 | 4 |
| LASER TOM | Toms | Factory Bank 2 - Kits2 v2.16 | 37 | 4 |
| PING | Percussion | Factory Bank 1 - Kits1 v2.16 | 6 | 6 |
| METAL PING | Percussion | Factory Bank 1 - Kits1 v2.16 | 43 | 6 |
| WOOD BAR | Percussion | Factory Bank 3 - Tuned v2.16 | 2 | 3 |
| WOOD KNOCK | Percussion | Factory Bank 1 - Kits1 v2.16 | 20 | 4 |
| FM KNOCK | Percussion | Factory Bank 2 - Kits2 v2.16 | 25 | 4 |
| FM MALLET | Percussion | Factory Bank 3 - Tuned v2.16 | 18 | 1 |
| BLIP | Percussion | Nord Drum 2 Tilliander Bank | 20 | 5 |
| SHAKER | Percussion | Factory Bank 1 - Kits1 v2.16 | 29 | 2 |
| CHIRP | Percussion | Factory Bank 1 - Kits1 v2.16 | 14 | 5 |
<!-- END GENERATED channels -->

## Sound library

How many distinct sounds each role has, and where the listed copy comes from.

<!-- BEGIN GENERATED sounds -->
| Role | Sounds | Channel presets | FACTORY kits | TECHNO/ELECTRO kits |
|---|---|---|---|---|
| KICK | 242 | 8 | 150 | 84 |
| SNARE | 207 | 8 | 160 | 39 |
| CLAP | 63 | 8 | 28 | 27 |
| HAT | 162 | 7 | 119 | 36 |
| CYMBAL | 61 | 3 | 32 | 26 |
| TOM | 274 | 8 | 194 | 72 |
| RIM | 42 | 1 | 38 | 3 |
| PERC | 337 | 7 | 232 | 98 |
| BELL | 76 | 0 | 53 | 23 |
| ZAP | 32 | 0 | 24 | 8 |
| SHAKER | 24 | 1 | 21 | 2 |
| NOISE | 62 | 0 | 43 | 19 |
| FX | 9 | 0 | 8 | 1 |
| All | 1591 | 51 | 1102 | 438 |
<!-- END GENERATED sounds -->
