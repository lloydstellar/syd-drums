#!/usr/bin/env python3
"""Writes THIRD-PARTY-NOTICES.txt: the licences of all code and fonts that end up in
Syd Drums and Syd Drums Single, for the release packages.

Usage (JUCE and the update check as configured, for example from a plugin build):
  python3 scripts/make_notices.py <JUCE source dir> <update-check source dir> THIRD-PARTY-NOTICES.txt
"""
import os
import sys

JUCE_SRC, UPDATE_CHECK, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
JUCE = os.path.join(JUCE_SRC, "modules")
SDK = "juce_audio_processors_headless/format_types"

# (title, what it is used for, licence file or None)
ENTRIES = [
    ("JUCE 9.0.6", "plug-in framework, AGPL-3.0 (see LICENSE)", None),
    ("Lloyd Stellar update check", "the update notice", os.path.join(UPDATE_CHECK, "LICENSE")),
    ("Michroma font", "numerals, preset name and read-out", os.path.join(ROOT, "assets/fonts/OFL-Michroma.txt")),
    ("Barlow Condensed font", "labels and values", os.path.join(ROOT, "assets/fonts/OFL-BarlowCondensed.txt")),
    ("VST3 SDK (Steinberg), via JUCE", "VST3 format", os.path.join(JUCE, SDK, "VST3_SDK/LICENSE.txt")),
    ("Audio Unit SDK (Apple), via JUCE", "Audio Unit format (macOS)", os.path.join(JUCE, "juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt")),
    ("LV2", "LV2 format (Linux)", os.path.join(JUCE, SDK, "LV2_SDK/lv2/COPYING")),
    ("lilv", "LV2 library in JUCE", os.path.join(JUCE, SDK, "LV2_SDK/lilv/COPYING")),
    ("serd", "LV2 library in JUCE", os.path.join(JUCE, SDK, "LV2_SDK/serd/COPYING")),
    ("sord", "LV2 library in JUCE", os.path.join(JUCE, SDK, "LV2_SDK/sord/COPYING")),
    ("sratom", "LV2 library in JUCE", os.path.join(JUCE, SDK, "LV2_SDK/sratom/COPYING")),
    ("zlib, via JUCE", "compression", os.path.join(JUCE, "juce_core/zip/zlib/LICENSE")),
    ("libpng, via JUCE", "PNG images", os.path.join(JUCE, "juce_graphics/image_formats/pnglib/LICENSE")),
    ("libjpeg, via JUCE", "JPEG images. This software is based in part on the work of the Independent JPEG Group.", None),
    ("libwebp, via JUCE", "WebP images", os.path.join(JUCE, "juce_graphics/image_formats/libwebp/COPYING")),
    ("HarfBuzz, via JUCE", "text shaping", os.path.join(JUCE, "juce_graphics/fonts/harfbuzz/COPYING")),
    ("SheenBidi, via JUCE", "bidirectional text", os.path.join(JUCE, "juce_graphics/unicode/sheenbidi/LICENSE")),
    ("LunaSVG, via JUCE", "SVG drawing", os.path.join(JUCE, "juce_graphics/drawables/lunasvg/LICENSE")),
    ("PlutoVG, via JUCE", "SVG drawing", os.path.join(JUCE, "juce_graphics/drawables/lunasvg/plutovg/LICENSE")),
    ("FLAC, via JUCE", "audio file support", os.path.join(JUCE, "juce_audio_formats/codecs/flac/Flac Licence.txt")),
    ("Ogg, via JUCE", "audio file support", os.path.join(JUCE, "juce_audio_formats/codecs/ogg/COPYING")),
    ("Vorbis, via JUCE", "audio file support", os.path.join(JUCE, "juce_audio_formats/codecs/vorbis/COPYING")),
    ("Opus, via JUCE", "audio file support", os.path.join(JUCE, "juce_audio_formats/codecs/opus/opus/COPYING")),
    ("libopusenc, via JUCE", "audio file support", os.path.join(JUCE, "juce_audio_formats/codecs/opus/libopusenc/COPYING")),
    ("opusfile, via JUCE", "audio file support", os.path.join(JUCE, "juce_audio_formats/codecs/opus/opusfile/COPYING")),
    ("libcurl (Linux only, not included)", "https for the update check", None),
    ("Built-in presets", "FACTORY and TECHNO/ELECTRO banks, channel presets and sound library", None),
]

# entries without a licence file that need a few words of explanation
TEXTS = {
    "libcurl (Linux only, not included)": """\
On Linux the update check uses the libcurl library of your system when it
runs. Syd Drums does not contain libcurl and does not need it to load; without
it the update check finds nothing. libcurl is made by Daniel Stenberg and many
contributors and is licensed under the curl licence:
https://curl.se/docs/copyright.html""",
    "Built-in presets": """\
FACTORY holds the 200 programs of the Nord Drum 2 factory banks version 2.16
(Kits1, Kits2, Tuned and Fantasy), which Clavia DMI AB publishes for free on
nordkeyboards.com. TECHNO/ELECTRO holds kits from two free artist banks on the
same site: the bank by Andreas Tilliander and the bank by Boska. The channel
presets and the sound library are single channels taken from these programs.
Only the sound settings are used; the kit names are our own. Thanks to Clavia,
Andreas Tilliander and Boska for sharing their sounds.

Nord and Nord Drum are names of Clavia DMI AB. Syd Drums is not affiliated
with Clavia DMI AB, Andreas Tilliander or Boska.""",
}

parts = ["""SYD DRUMS - THIRD-PARTY NOTICES
===============================

Syd Drums and Syd Drums Single are licensed under the GNU Affero General Public
License v3 (LICENSE). They contain code and fonts from the projects below. Their
copyright notices and licences follow, and at the end the sources of the
built-in presets.
"""]
for title, use, path in ENTRIES:
    parts.append("\n\n" + "-" * 76 + f"\n{title}\n{use}\n" + "-" * 76 + "\n")
    if path:
        with open(path, encoding="utf-8", errors="replace") as f:
            parts.append("\n" + f.read().strip() + "\n")
    elif title in TEXTS:
        parts.append("\n" + TEXTS[title] + "\n")

with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    f.write("".join(parts))
print(f"wrote {OUT}")
