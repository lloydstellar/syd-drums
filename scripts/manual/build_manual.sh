#!/bin/sh
# Builds the manual: screenshots, figures, docs/manual/Syd-Drums-Manual.html and
# docs/manual/Syd-Drums-Manual.pdf. Needs the plugin build in out/plugin
# (SYD_BUILD_PLUGIN=ON, see CLAUDE.md), xvfb-run, ImageMagick (magick) and Chromium.
#
#   scripts/manual/build_manual.sh          everything
#   scripts/manual/build_manual.sh --text   only HTML and PDF, from the images already there
#
# Run it again after every interface change, so the screenshots stay current.
set -eu

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
BUILD="$ROOT/out/plugin"
SNAP="$BUILD/syd-ui-snapshot_artefacts/Release/syd-ui-snapshot"
SNAP1="$BUILD/syd-ui-snapshot-single_artefacts/Release/syd-ui-snapshot-single"
RENDER="$BUILD/syd-render"
DOC="$ROOT/docs/manual"
IMG="$DOC/images"
VERSION=$(sed -n 's/^project(SydDrums VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
for f in "$SNAP" "$SNAP1" "$RENDER"; do
    [ -x "$f" ] || { echo "missing $f: build out/plugin first (CLAUDE.md, Building)" >&2; exit 1; }
done
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$IMG" "$WORK/home"

# Screenshots at twice the design size (2880 x 1800), in a throw-away home folder so the
# user's own theme, window size and USER bank play no part. Kits: TECHNO/ELECTRO is bank 1,
# FACTORY bank 0.
shot() { # name snapshot-options...
    name=$1
    shift
    (cd "$WORK" && HOME="$WORK/home" XDG_CONFIG_HOME="$WORK/home/.config" LLOYDSTELLAR_NO_UPDATE_CHECK=1 \
        xvfb-run -a "$SNAP" "$name.png" 2 "$@" > /dev/null 2>&1)
}
shot1() { # the same for Syd Drums Single
    name=$1
    shift
    (cd "$WORK" && HOME="$WORK/home" XDG_CONFIG_HOME="$WORK/home/.config" LLOYDSTELLAR_NO_UPDATE_CHECK=1 \
        xvfb-run -a "$SNAP1" "$name.png" 2 "$@" > /dev/null 2>&1)
}
keep() { # name: the whole window, at 1.5 x (2160 x 1350)
    magick "$WORK/$1.png" -resize 2160x -strip "$IMG/$1.png"
}
crop() { # source x y w h out, in design units (1440 x 900)
    magick "$WORK/$1.png" -crop "$(($4 * 2))x$(($5 * 2))+$(($2 * 2))+$(($3 * 2))" +repage -strip "$IMG/$6.png"
}

if [ "${1:-}" != "--text" ]; then
magick assets/brand/syd-drums-logo.png -resize 1800x -strip "$IMG/logo.png"

KIT="--kit 1:57"         # TECHNO/ELECTRO 58, CLICK ECHO KIT
STUDIO="--kit 0:0"       # FACTORY 1, PUNCHY STUDIO

shot kit --page 0 --theme red $STUDIO --mute 4
keep kit
crop kit 0 0 720 44 strip-a
crop kit 720 0 720 44 strip-b
magick "$IMG/strip-a.png" -background white -splice 0x16 "$IMG/strip-b.png" -append "$IMG/strip.png"
rm "$IMG/strip-a.png" "$IMG/strip-b.png"
crop kit 0 44 880 110 header
crop kit 1100 60 340 82 switch
crop kit 0 154 260 170 kit-left
crop kit 260 154 394 716 kit-columns

# the master effects: all off, and the starting point for techno from chapter 8 with the mouse
# on DRIVE (tooltip, and the read-out below)
shot master-off --page 0 --theme red $STUDIO
crop master-off 0 490 260 330 master-off
shot master-on --page 0 --theme red $STUDIO --set master_compressor=40 --set master_drive=25 \
    --set master_crunch=20 --set master_transients=130 --hover-on master_drive
crop master-on 0 490 260 330 master-on

shot channel --page 2 --theme red $STUDIO --hover
keep channel
shot plain --page 2 --theme red $STUDIO
crop plain 260 140 600 440 tone
crop plain 860 140 580 440 noise
crop plain 260 580 697 320 bottom-left
crop plain 957 580 483 320 bottom-right
crop plain 0 140 260 440 channel-left

# labels that follow the wave: A1 (greyed), A6 pulse, F4 spread, t1 T-bridge
shot wave-a1 --page 2 --theme red $STUDIO --set c2_tone_wave=0
crop wave-a1 260 140 600 300 tone-a1
shot wave-f1 --page 2 --theme red $STUDIO --set c2_tone_wave=9 --set c2_tone_timbre=20
crop wave-f1 260 140 600 300 tone-f1

# drawings: Dec Lo on (two curves), an LFO noise envelope, a band-pass filter
shot drawings --page 2 --theme red $STUDIO --set c2_tone_dec_lo=12 --set c2_tone_decay=30 \
    --set c2_noise_atk_mode=2 --set c2_noise_attack=12 --set c2_noise_decay=22 \
    --set c2_noise_filter_type=3 --set c2_noise_filter_res=14
crop drawings 260 430 600 150 drawing-tone
crop drawings 990 430 450 150 drawing-noise

# echo in use: FACTORY 36, DEEP SINE ECHO, channel 3, with Sync off so the kit's tempo plays
shot echo --page 3 --theme red --kit 0:35 --set echo_sync=0
crop echo 957 580 483 320 echo

shot browser-kits --page 0 --theme red $KIT --browser kits
keep browser-kits
shot browser-sounds --page 3 --theme red $KIT --browser sounds
keep browser-sounds
crop browser-sounds 260 140 1180 110 browser-top

shot1 single --page 1 --theme red
keep single

shot theme-black --page 0 --theme black $KIT
keep theme-black
shot theme-white --page 1 --theme white $KIT
keep theme-white

python3 -I scripts/manual/make_figures.py "$RENDER" "$IMG" > /dev/null
fi

# Assemble: figures inline (so they take the page's fonts), screenshots with captions, the
# callouts on the two overview screenshots, the version.
python3 -I - "$DOC" "$VERSION" <<'EOF'
import os, re, sys
d, version = sys.argv[1], sys.argv[2]
src = open(os.path.join(d, "manual.src.html")).read()
captions = {
    "kit": "The KIT page with the FACTORY kit PUNCHY STUDIO. Channel 4 is muted, so its column is dark.",
    "strip": "The status strip: MENU, one cell per channel with hit light, number and meter, then the master level, CLIP and the master meter.",
    "header": "The left part of the header: logo, bank and position, and the kit name with its arrows.",
    "switch": "The two theme buttons (here black and white, since red is in use) above the page switch.",
    "kit-left": "The left column of the KIT page.",
    "kit-columns": "Two KIT columns. Each has the eight quick controls, level and pan.",
    "master-off": "MASTER FX as it starts: all four effects OFF. The caption is dimmed and the sound is the engine's own.",
    "master-on": "The starting point for techno, with the mouse on DRIVE. The caption is lit, and the read-out shows the last control touched.",
    "channel": "A channel page: channel 2 of PUNCHY STUDIO. The mouse rests on FREQ in the NOISE block, so its tooltip shows.",
    "tone": "The TONE block. The wave is d4 DRUM HEAD 4, so Spectra reads OVERTONE TUNE and Timbre reads PARTIALS.",
    "tone-a1": "With A1 SINE the four wave controls have nothing to do, so they are greyed out.",
    "tone-f1": "With F1 FM 1 the same four controls become FM RATIO, FM AMOUNT, FM ENV and FM DECAY.",
    "noise": "MIX and the NOISE block, with the noise level and the filter curve at the bottom.",
    "bottom-left": "CLICK, DIST and EQ.",
    "bottom-right": "ECHO and OUTPUT. The tempo row in ECHO is shared by all six channels.",
    "channel-left": "The left column of a channel page: number, name, M and S, the setup rows and the channel actions.",
    "drawing-tone": "Tone level with Dec Lo on: the solid line is a hit at full velocity, the thin line a hit at velocity 40.",
    "drawing-noise": "Noise level in LFO2 mode, and the filter curve of BP12 with some resonance.",
    "echo": "Channel 3 of the FACTORY kit DEEP SINE ECHO: Feedback 10, Amount 20. Sync is off, so the kit's own tempo plays.",
    "browser-kits": "The preset browser on KITS. The left column jumps to a bank or a group.",
    "browser-sounds": "SOUNDS, opened from channel 3. It shows the sounds of the same role (HAT) and loads into channel 3.",
    "browser-top": "The top row of SOUNDS: PREVIEW, LOAD INTO with the six channels, LOAD and CLOSE.",
    "single": "Syd Drums Single: one channel page, without the channel tabs, mute and solo.",
    "theme-black": "The black theme.",
    "theme-white": "The white theme.",
}
def shot(m):
    name, cls = m.group(1), m.group(2) or ""
    return (f'<figure class="shot {cls.strip()}"><img src="images/{name}.png" alt="">'
            f'<figcaption>{captions[name]}</figcaption></figure>')
def svg(m):
    return '<figure class="fig">' + open(os.path.join(d, "images", m.group(1) + ".svg")).read() + "</figure>"
def tour(name, dots):
    t = f'<figure class="shot tour"><img src="images/{name}.png" alt="">'
    t += "".join(f'<span class="dot" style="left:{x / 1440 * 100:.2f}%;top:{y / 900 * 100:.2f}%">{n}</span>'
                 for n, x, y, _ in dots)
    t += '</figure><div class="legend">' + "".join(f"<div><b>{n}</b>{txt}</div>" for n, _, _, txt in dots) + "</div>"
    return t
kit_dots = [(1, 130, 22, "Status strip: MENU, hit lights, meters, master"),
            (2, 252, 70, "Logo"),
            (3, 885, 118, "Bank, position and kit name: click to browse"),
            (4, 1392, 82, "Theme buttons"),
            (5, 1270, 140, "Page switch: KIT and channels 1 to 6"),
            (6, 140, 240, "Kit actions, echo tempo, MIDI channel"),
            (7, 130, 632, "Master effects"),
            (8, 245, 752, "Read-out of the last control you touched"),
            (9, 368, 222, "Channel column: number, name, MIDI note"),
            (10, 457, 470, "Eight quick controls per channel"),
            (11, 457, 852, "Level and pan"),
            (12, 1305, 878, "lloydstellar.nl")]
ch_dots = [(1, 80, 230, "Channel number and name"),
           (2, 160, 342, "Setup: MIDI note, velocity curve, chromatic, output"),
           (3, 215, 515, "Channel actions"),
           (4, 130, 712, "Master effects"),
           (5, 560, 165, "TONE: the body of the sound"),
           (6, 924, 240, "MIX: tone against noise"),
           (7, 1200, 165, "NOISE: filtered noise and its envelope"),
           (8, 700, 525, "Tone level drawing"),
           (9, 1237, 470, "Noise level and filter curve"),
           (10, 385, 603, "CLICK, DIST, EQ"),
           (11, 1100, 860, "ECHO and OUTPUT")]
out = src.replace("<!-- tour:kit -->", tour("kit", kit_dots)).replace("<!-- tour:channel -->", tour("channel", ch_dots))
out = out.replace("@VERSION@", version)
out = re.sub(r"<!-- shot:([a-z0-9-]+)( [a-z]+)? -->", shot, out)
out = re.sub(r"<!-- svg:([a-z0-9-]+) -->", svg, out)
out = out.replace("Edit this file, not Syd-Drums-Manual.html.", "Generated from manual.src.html; do not edit.")
open(os.path.join(d, "Syd-Drums-Manual.html"), "w").write(out)
EOF

chromium --headless=new --no-sandbox --disable-gpu --no-pdf-header-footer \
    --print-to-pdf="$DOC/Syd-Drums-Manual.pdf" "file://$DOC/Syd-Drums-Manual.html" 2> /dev/null
echo "docs/manual/Syd-Drums-Manual.pdf"
