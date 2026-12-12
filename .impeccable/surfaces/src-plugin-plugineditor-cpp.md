---
version: 1
slug: "src-plugin-plugineditor-cpp"
primary_target: "src/plugin/PluginEditor.cpp"
related_targets: []
---

# Plugin window (Syd Drums and Syd Drums Single)

Scope: the whole plugin editor, drawn in JUCE at a fixed design size (1440 x 900) and scaled. Pages: KIT (leads; Erik's main task is balancing the kit) and one page per channel. Mode: operate. Audience and facts: PRODUCT.md. Answers 2026-12-12: studio sound design; laptop and large monitor; main task balance the kit; must feel neither gamer, corporate, hardware imitation nor busy; must show at a glance which channel plays, levels and clipping, mute and solo.

Open decisions: the risk that small white values on full red tire the eyes over long sessions; to be checked on the channel page sketch and in the JUCE build at laptop scale.

## Direction contract

THESIS: The window is a techno night flyer on a strict Swiss grid: one flat red sheet, white type, six columns. It refuses the category default of dark grey panels with glowing knobs.

OWN-WORLD: Brand red #B9031A owns the whole ground; white #FFFFFF for type, knob arcs and active states; pale red #F6C7CD for secondary labels; deep red #8E0214 for muted or inactive columns; near-black #140A0B only for the status strip with hit lights and meters; yellow #FFD84D only for clipping. Michroma for numerals, preset name and the read-out; Barlow Condensed Medium in caps with +0.045 em tracking for labels and values. Knobs are thin white arcs on red, no 3D, no shadows; 1 px white hairlines divide columns; 2 px white rule under the header.

STORY: The producer sees the whole kit at once, spots which channel fires and how loud, balances pitch, decay, mix and level across six columns, then opens a channel by its number to shape it fully, and saves the kit.

FIRST VIEWPORT: Black status strip on top (logo, six hit lights with meters, master and clip). Header: bank and position, preset name in Michroma with previous/next and a changed dot, page switch KIT 1-6 at the right. Left column 260 px: save, random, undo, echo setting, and the last touched value large at the bottom. Six columns: huge channel numeral, name and note, mute and solo, eight quick knobs in pairs, level bar with pan.

FORM: Club flyer, IMPECCABLE'S PICK card, ordered position 1 of the grounded list; seed:31b16210f35d5b26. Signature move: the channel numerals set huge in Michroma as the column heads, like line-up names on a flyer; a muted column drops to deep red with its numeral faded.

FINISH: "unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance"
