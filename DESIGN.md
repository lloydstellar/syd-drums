---
name: Syd Drums
description: Six-channel drum synthesizer plugin, drawn as one flat red flyer sheet on a strict column grid.
colors:
  brand-red: "#B9031A"
  deep-red: "#8E0214"
  ink: "#140A0B"
  white: "#FFFFFF"
  pale-red: "#F6C7CD"
  clip-yellow: "#FFD84D"
  ink-line: "#3A2023"
  ink-ring: "#6E3238"
  ink-muted: "#8A5A5F"
  ink-selected: "#2A1416"
  muted-numeral: "#D98A94"
  hairline: "#FFFFFF59"
  track: "#FFFFFF38"
typography:
  numeral-channel:
    fontFamily: "Michroma"
    fontSize: "120px"
    fontWeight: 400
    letterSpacing: "-0.02em"
  numeral-kit:
    fontFamily: "Michroma"
    fontSize: "92px"
    fontWeight: 400
    letterSpacing: "-0.02em"
  readout:
    fontFamily: "Michroma"
    fontSize: "34px"
    fontWeight: 400
    letterSpacing: "0em"
  preset-name:
    fontFamily: "Michroma"
    fontSize: "30px"
    fontWeight: 400
    letterSpacing: "0.01em"
  wave-code:
    fontFamily: "Michroma"
    fontSize: "22px"
    fontWeight: 400
    letterSpacing: "0em"
  section-title:
    fontFamily: "Michroma"
    fontSize: "13px"
    fontWeight: 400
    letterSpacing: "0.08em"
  channel-name:
    fontFamily: "Barlow Condensed"
    fontSize: "24px"
    fontWeight: 600
    letterSpacing: "0.08em"
  note:
    fontFamily: "Barlow Condensed"
    fontSize: "20px"
    fontWeight: 500
    letterSpacing: "0.08em"
  body:
    fontFamily: "Barlow Condensed"
    fontSize: "16px"
    fontWeight: 500
    letterSpacing: "0.045em"
    fontFeature: "tnum"
  value:
    fontFamily: "Barlow Condensed"
    fontSize: "14px"
    fontWeight: 500
    letterSpacing: "0.045em"
    fontFeature: "tnum"
  control:
    fontFamily: "Barlow Condensed"
    fontSize: "14px"
    fontWeight: 600
    letterSpacing: "0.045em"
    fontFeature: "tnum"
  label:
    fontFamily: "Barlow Condensed"
    fontSize: "12px"
    fontWeight: 500
    letterSpacing: "0.045em"
    fontFeature: "tnum"
  tag:
    fontFamily: "Barlow Condensed"
    fontSize: "11.5px"
    fontWeight: 600
    letterSpacing: "0.08em"
    fontFeature: "tnum"
rounded:
  none: "0px"
spacing:
  hair: "4px"
  xs: "6px"
  sm: "8px"
  column-inset: "14px"
  md: "16px"
  block-inset: "18px"
  gutter: "28px"
  strip: "44px"
  left-column: "260px"
components:
  toggle-box:
    textColor: "{colors.white}"
    typography: "{typography.control}"
    rounded: "{rounded.none}"
    height: "20px"
    padding: "0 8px"
  toggle-box-on:
    backgroundColor: "{colors.white}"
    textColor: "{colors.brand-red}"
  segments:
    textColor: "{colors.white}"
    typography: "{typography.control}"
    rounded: "{rounded.none}"
    height: "24px"
    padding: "0 9px"
  segments-on:
    backgroundColor: "{colors.white}"
    textColor: "{colors.brand-red}"
  knob:
    textColor: "{colors.white}"
    typography: "{typography.value}"
    size: "54px"
  knob-quick:
    size: "60px"
  page-switch:
    textColor: "{colors.white}"
    typography: "{typography.control}"
    rounded: "{rounded.none}"
  page-switch-on:
    backgroundColor: "{colors.white}"
    textColor: "{colors.brand-red}"
  status-strip:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.white}"
    height: "44px"
  clip-lamp-on:
    backgroundColor: "{colors.clip-yellow}"
    textColor: "{colors.ink}"
    typography: "{typography.control}"
  popup-menu:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.white}"
    typography: "{typography.body}"
    height: "24px"
  tooltip:
    backgroundColor: "{colors.deep-red}"
    textColor: "{colors.white}"
    height: "26px"
    padding: "0 10px"
  text-entry:
    backgroundColor: "{colors.white}"
    textColor: "{colors.brand-red}"
    rounded: "{rounded.none}"
    height: "22px"
---

# Design System: Syd Drums

## Overview

**Creative North Star: "The Club Flyer"**

The plugin window is a techno night flyer set on a strict Swiss grid: one flat sheet of the brand red, white type, and the six channels laid out like the line-up. The channel numerals are the headliners, set huge in Michroma at the head of each column. Everything else is small, condensed and in capitals, the way the support acts and venue details sit on a printed flyer. It turns down the category default of dark grey panels with glowing, shaded knobs, and it does not imitate the hardware panel.

The interface is a JUCE component drawn at a fixed design size of 1440 x 900 and scaled as a whole (960 to 2880 px wide). All values in this file are design-size pixels as the C++ uses them; nothing reflows at other sizes. The only place the sheet is not red is the near-black status strip at the top, which carries the live signal: hit lights, meters, master level and the clip lamp. Yellow appears only when the output clips.

State is shown by changing the ground, never by adding effects. A muted channel drops its whole column to deep red and fades its numeral. A hit lights a 6 px white bar along the top edge of the column for 110 ms. An active choice is a white fill with red text. A control that the current wave does not use is drawn at 35 % opacity.

**Key Characteristics:**
- One flat red ground (#B9031A); depth comes from tone (deep red, ink), not shadows.
- White for type, knob arcs and active states; pale red for secondary labels.
- Huge Michroma numerals as column heads; Barlow Condensed capitals with extra tracking for every label and value.
- Square corners everywhere; 1 px hairlines divide the grid.
- Fixed 1440 x 900 canvas, scaled as a whole.

## Colors

A two-colour print palette, red and white, with a near-black strip for live signal and one warning colour. The names below are the red theme, the default; the black and white themes (decision 21) fill the same roles with other values, see Themes.

### Primary
- **Brand Red** (#B9031A): the ground of the whole window, measured from the logo (decision 9). Also the text colour inside every white fill, and the highlight of a popup menu row.
- **White** (#FFFFFF): type, knob value arcs, level bars, meters, the active fill of toggles, segments and the page switch, the 2 px rule under the header, the hit bar.

### Secondary
- **Pale Red** (#F6C7CD): secondary labels (knob labels, setup row names, bank position, captions under drawings, the "last touched" line), outlines of inactive toggles and segments, the 1 px rule above the read-out. Hover turns pale text white.
- **Deep Red** (#8E0214): the ground of a muted or silenced column or channel, and the tooltip background.
- **Muted Numeral** (#D98A94): the channel numeral of a muted column.

### Tertiary
- **Clip Yellow** (#FFD84D): the CLIP lamp fill when the output clips. Nothing else.

### Neutral
- **Ink** (#140A0B): the status strip, popup menus and alert windows.
- **Ink Line** (#3A2023): dividers and meter tracks in the strip, menu borders and separators.
- **Ink Ring** (#6E3238): an unlit hit light, the outline of the unlit CLIP lamp.
- **Ink Muted** (#8A5A5F): text of a muted channel in the strip, disabled menu items.
- **Ink Selected** (#2A1416): the strip cell of the channel whose page is open.
- **Hairline** (white at 35 %): 1 px dividers between columns and blocks on the red, the top rule of each drawing.
- **Track** (white at 22 %): the unfilled part of knob arcs and the zero line of the filter curve.

### Named Rules

**The One Sheet Rule.** The window ground is brand red; deep red replaces it only for a muted channel, and ink only for the status strip and the menus and alerts that float above the sheet. No other background colour exists.

**The Yellow Means Clipping Rule.** Clip Yellow is used for the clip lamp and for nothing else, so it can never be mistaken for decoration.

**The Inverted Active Rule.** Every on state (toggle, segment, page tab, update badge) is a solid white fill with the ground colour as text. On a muted column that text is deep red, so the fill takes the column's ground.

### Themes

Three themes, chosen with the two squares at the right end of the header (they show the two themes not in use; tooltip "Red theme", "Black theme", "White theme") and remembered per user in `Interface.settings`. In code each theme is a `ui::Palette` (`Theme.h`); `ui::theme::current()` returns the one in use, and every paint reads its colours from it, so a switch repaints every open editor. Each theme maps the same roles:

| Role | Red (default) | Black | White |
|---|---|---|---|
| ground | #B9031A | #0B0B0C | #FFFFFF |
| ink (type, arcs, active fills, rules) | #FFFFFF | #FFFFFF | #111111 |
| secondary (labels, inactive outlines) | #F6C7CD | #B8B8BE | #5C5C63 |
| muted ground (muted column) | #8E0214 | #26262A | #E3E3E6 |
| muted numeral | #D98A94 | #808088 | #76767E |
| hairline / track | ink at 35 % / 22 % | same | same |
| strip | #140A0B | #202024 | #141414 |
| strip line / ring / muted / selected | #3A2023 / #6E3238 / #8A5A5F / #2A1416 | #3A3A40 / #5C5C64 / #8C8C94 / #303036 | #38383C / #64646A / #8C8C94 / #2C2C2E |
| strip ink / strip secondary | #FFFFFF / #F6C7CD | #FFFFFF / #B8B8BE | #FFFFFF / #C4C4C9 |
| menu, alert | strip colours, highlight #B9031A | strip colours, highlight #45454C | strip colours, highlight #3A3A3E |
| tooltip | #8E0214, white text | #303036, white text, #45454C outline | #141414, white text |
| clip lamp | #FFD84D, strip text | same | same |

Contrast of text on its ground: ink 6.8:1 (red), 19.7:1 (black), 18.9:1 (white); secondary 4.5:1, 10.0:1, 6.6:1; on a muted column ink 9.7:1, 15.1:1, 14.7:1 and secondary 6.4:1, 7.6:1, 5.2:1. A control the wave does not use is drawn at 35 % on purpose (1.8:1, 3.1:1, 2.3:1): it is inactive, not text to read.

The strip, menus, alerts and tooltips stay dark in every theme, so the hit lights, meters and the yellow clip lamp read the same everywhere. The black and white themes use no red. The logo is a mask of `assets/brand/syd-drums-logo.png` (alpha = how far each pixel lies from #B9031A towards white), filled with the ink on the ground; in the red theme it is identical to the file.

## Typography

**Display Font:** Michroma (embedded, SIL OFL), the free face closest to the logo's Eurostile Extended. Used only for things that are read as names or numbers at a glance: channel numerals, the preset name, the read-out, wave codes and block titles.

**Label Font:** Barlow Condensed Medium 500 and SemiBold 600 (embedded, SIL OFL), a DIN 1451 style face. Always in capitals, tracking +0.045 em by default (+0.08 em for tags, notes and the MENU item), tabular figures so values do not jump while a knob turns.

### Hierarchy
- **Numeral Channel** (Michroma 400, 120 px, -0.02 em): the channel number at the top of the channel page's left column; shrinks to fit 210 px, down to 48 px.
- **Numeral Kit** (Michroma 400, 92 px, -0.02 em): the head of each KIT column, baseline at 98 px.
- **Read-out** (Michroma 400, 34 px): the last touched value at the bottom of the left column; the unit is set at half size on the same baseline; the whole line shrinks to fit.
- **Preset Name** (Michroma 400, 30 px on KIT, 26 px on channel pages, +0.01 em): the header name, with chevrons either side and a 9 px white dot when changed.
- **Wave Code** (Michroma 400, 22 px in the wave selector, 14 px in pale red in a KIT column head).
- **Section Title** (Michroma 400, 13 px, +0.08 em): TONE, MIX, NOISE, CLICK, DIST, EQ, ECHO, OUTPUT.
- **Channel Name** (Barlow SemiBold in capitals, 24 px +0.08 em on the channel page, 20 px +0.08 em in KIT columns). A channel without a name shows its wave instead: on the channel page the wave name, in a KIT column the wave code and name at 16 px +0.05 em in pale red.
- **Note** (Barlow Medium, 20 px, +0.08 em): the MIDI note in a KIT column head.
- **Body** (Barlow Medium, 16 px): popup menus, combo boxes, labels, the level number and pan in KIT columns.
- **Value** (Barlow Medium, 14 px): knob values (a unit after a number can be set at 75 % on the same baseline), action words (SAVE, RANDOM KIT, UNDO), setup rows, the bank position.
- **Control** (Barlow SemiBold, 14 px): text inside toggles, segments and the page switch; 13 px in segment groups by default, 12 px for GROUP.
- **Label** (Barlow Medium, 12 px): knob labels, drawing captions, the "last touched" line.
- **Tag** (Barlow SemiBold, 11.5 px, +0.08 em): MUTED, SOLO, SILENT tags.

### Named Rules

**The Squeeze Before Wrap Rule.** Text that does not fit is narrowed horizontally to at most 80 % of its width, then clipped. It never wraps and never drops below its role size except where a role says it shrinks (numeral, read-out).

## Layout

A fixed canvas of 1440 x 900, scaled as a whole. From the top: the status strip (44 px), the header (92 px plus a 16 px gap on KIT, 76 px on channel pages) closed by a 2 px white rule, then the page.

The left column is always 260 px wide with a 28 px gutter and holds the actions, setup rows and, at the bottom, the MASTER FX block with the read-out under it (14 px apart). On the KIT page the remaining 1180 px is split into six equal columns (about 196.7 px each), each opened by a 1 px hairline, with a 14 px inset; the eight quick knobs sit in two sub-columns 8 px apart, on a 128 px row pitch starting at y 178. On a channel page the blocks follow signal flow: TONE (600 px), MIX (130 px), NOISE (450 px) in the top band (440 px high), then CLICK, DIST, EQ, ECHO, OUTPUT across the bottom band at widths 1 : 1.25 : 1 : 1 : 1.25. Blocks are inset 18 px and divided by hairlines on their right and bottom edges.

The status strip uses 160 px cells from x 260, one per channel, with the master section after a divider at x 1220. The `lloydstellar.nl` link sits bottom right. The theme squares (14 px, 8 px apart) end at x 1412, 12 px above the page switch.

On a channel page the drawings sit at the bottom of the top band, 124 px high: the tone level under the TONE knobs (563 px wide), the noise level (222 px) and the filter curve (178 px) under the NOISE controls.

Spacing steps observed: 4 (label gap under a knob, tooltip offset), 6 (between M and S, sub-gaps), 8, 14 (KIT column inset), 16 (between paired action words), 18 (block inset), 28 (left gutter). Action rows in the left column sit on a 31 px pitch.

## Elevation & Depth

Flat. There are no shadows, gradients or glows anywhere. Depth is tonal: the strip and menus are ink above the red sheet, a muted column sinks to deep red, a selected strip cell goes one step lighter (ink selected). Overlays (popup menus, tooltips, alerts) are plain filled rectangles; menus carry a 1 px ink-line border.

### Named Rules

**The Print Rule.** Nothing on the sheet casts a shadow or has a 3D bevel. If something needs to stand out, change its fill or its colour.

## Shapes

Square corners on every rectangle: toggles, segments, the page switch, the wave selector, tooltips, menus, the text entry, level bars and meters. Outlines are 1 px (white on active containers such as the page switch and wave selector, pale red on inactive toggles and segment groups). Circles appear only as small dots with a meaning: the hit lights in the strip, the preset-changed dot, the tick in a menu. Knobs are open arcs of 270 degrees with butt ends, 6 px thick (8 px at 80 px diameter and up). Chevrons are drawn from a 12 x 12 path with a 1.8 px stroke. Drawings (level curves, filter curve) use 2 px ink lines with round joins, 1.5 px at 60 % for the soft-hit curve, grid lines in ink at 14 %.

## Components

### Knob
The workhorse: a flat white arc on red. Track arc in Track, value arc in white from the 7:30 position (from 12 o'clock for bipolar knobs such as Bend; a 2 px tick marks zero). Label below in pale red (white on hover), value below that in white. Diameters: 54 px default, 60 px for KIT quick knobs, 58 px in the channel page's bottom band, 42 px in the MASTER FX block. Drag (Shift for fine), wheel, double-click resets, click the value to type, right-click for the menu with the host's entries (decision 14). When the wave does not use the parameter, the whole knob draws at 35 % opacity.

### Toggle Box (M, S, GROUP)
Square box 20 px high, text padded 8 px a side. Off: 1 px pale outline (white on hover), white text. On: white fill, text in the column's ground colour.

### Segments
A row of choices in one 1 px pale outline, 24 px high, each segment 18 px wider than its widest text. The active segment is a white fill with ground-coloured text. A segment that stands for a range shows the current value of that range and opens a list on click.

### Page Switch
KIT and 1 to 6 in a 1 px white outline at the right of the header; the open page is a white fill with red text.

### Status Strip
Ink band, 44 px. MENU at the left (pale, white on hover). Per channel: a hit light (white when lit, ink ring when not), the number, a tag when muted, and a 6 px meter (white on an ink-line track) that falls 0.03 per frame at 30 Hz. Master level, the CLIP lamp (ink-ring outline and ink-muted text when off, yellow fill with ink text on clipping) and the master meter at the right.

### KIT Column
Signature component. A huge numeral, then the head row (the channel name and the MIDI note; without a name, the wave code in pale Michroma and the wave name), M, S, tag and GROUP toggles, eight quick knobs in pairs, and a level bar with the level number and pan at the bottom. Muted: the whole column is deep red, its numeral muted numeral. Hit: a 6 px white bar across the top edge. When the channel has a name, the wave moves to two small pale lines right-aligned beside the numeral, level with its top (code in Michroma 12 px, name in Barlow 13 px). Double-clicking the name opens a text entry in its place.

### Read-out
A 1 px pale rule, the line "LAST TOUCHED · <parameter>" in pale label type, then the value in Michroma 34 px with its unit at half size.

### Master FX
The four master effects (decision 23) in the side column of every page, 204 x 208 px, built like the read-out: a 1 px pale rule, the caption "MASTER FX" in label type 12 px (pale while every effect is off, the ink while any is on) with "MAIN OUT" right-aligned at 60 % in Syd Drums, then two rows of two 42 px knobs (COMPRESSOR, DRIVE / CRUNCH, TRANSIENTS, in signal order) in 102 px cells, 10 px between the rows. Transients is bipolar. On the KIT page the block ends 14 px above the read-out; on a channel page the read-out moves down to y 680 to make room.

### Block
A channel page section: Michroma title at top left, an optional pale right-aligned note in Barlow SemiBold 15 px, hairlines on the right and bottom.

### Theme Squares
Two 14 px squares filled with the grounds of the two themes not in use, each with a 1 px outline in the ink; hovering adds a second outline 3 px out. A click switches the theme.

### Drawings
Fixed axes, so a knob moves the curve and never rescales the plot. The tone and noise levels share a log time axis from 1 ms to 20 s (grid lines at 10 ms, 100 ms, 1 s, 10 s, labelled under the plot) and a level axis from 0 to -60 dB (grid lines at -20 and -40 dB, labelled at the right end). Both are measured from a hit rendered on an engine of their own (decision 21). The decay time is marked with a 2 x 10 px tick on the curve and the knob's value beside it in SemiBold 12 px. The filter curve has a log axis from 20 Hz to 20 kHz (grid at 100, 1K, 10K), +18 to -42 dB with 0 dB (LP12's pass band at Res 0) in Track, and the cutoff marked like the decay. Captions sit at the top right in secondary Label type.

### Preset Browser
A sheet over the page below the header (decision 22), on the theme's ground. KITS and SOUNDS as boxes at the top, the left column for jumping to a bank, group or role, the list on the right in Body and Label type with hairlines between sections. The selected row is filled with the ink and its text takes the ground; a hovered row gets a 1 px ink outline. LOAD is an outlined box that fills with the ink on hover. All colours come from `ui::theme::current()`.

### Popup Menu and Tooltip
Menus: ink ground, 1 px ink-line border, 24 px rows in Body type, highlighted row in brand red, a 6 px dot for the ticked item, section headers in pale Tag-like type (13 px SemiBold, +0.08 em). Tooltips: deep red, 26 px high, white Barlow Medium 15 px, placed above the hovered control.

### Text Entry
Opens over a value when clicked: white field with red text, 1 px white border, square, at least 76 x 22 px.

## Do's and Don'ts

### Do:
- **Do** keep the whole sheet brand red (#B9031A) and show a muted channel by switching its column to deep red (#8E0214). In the black and white themes the same rule holds with their ground and muted ground.
- **Do** read every colour from `ui::theme::current()`, never a hard-coded value, so all three themes work.
- **Do** mark every active state with a white fill and ground-coloured text.
- **Do** set labels and values in Barlow Condensed capitals with +0.045 em tracking and tabular figures.
- **Do** keep Michroma for numerals, the preset name, the read-out, wave codes and block titles.
- **Do** divide columns and blocks with 1 px white hairlines at 35 % opacity.
- **Do** draw a parameter the current wave does not use at 35 % opacity rather than hiding it.
- **Do** place every value in design-size pixels on the 1440 x 900 canvas and let the editor scale.

### Don't:
- **Don't** use Clip Yellow (#FFD84D) for anything but the clip lamp.
- **Don't** use ink (#140A0B) as a ground on the sheet itself; it belongs to the status strip and the menus and alerts above the sheet.
- **Don't** add shadows, gradients, glows, bevels or 3D knobs.
- **Don't** round the corners of boxes, segments, menus or tooltips.
- **Don't** set small labels or values in Michroma; it is too wide below 13 px.
- **Don't** use thin or light weights for white text on red; Medium 500 is the lightest.
- **Don't** use the word "Nord" anywhere in the interface (decision 1).
