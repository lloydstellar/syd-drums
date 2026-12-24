# Syd Drums Rack for Ableton Live and Push

A Drum Rack preset with one Syd Drums in it. The pads C1 to F1 play channels 1 to 6.

Download: [Syd Drums Rack.adg](https://github.com/lloydstellar/syd-drums/raw/main/ableton/Syd%20Drums%20Rack.adg)

You need Ableton Live 12.4 or later and the VST3 of [Syd Drums](https://lloydstellar.nl/syd-drums.html). The rack does not contain the plugin. On a Push 3 Standalone, connect it to a computer that runs Live, because plugins do not run on the Push itself.

## Install

1. Install Syd Drums and let Live rescan its plugins.
2. Drag `Syd Drums Rack.adg` into the User Library in Live's browser.
3. Drag the rack from the browser onto a MIDI track.

## Controls

The macros are Mute 1 to 6, Master, Comp, Drive, Crunch, Transients, Echo Sync and Echo Division.

For the sound of a channel, select the chain Syd Drums in the rack. The plugin's parameters are ordered in groups of eight. Groups 1 to 6 are channels 1 to 6, with Tone Pitch, Tone Bend, Tone Decay, Mix, Noise Filter Freq, Noise Decay, Click Level and Dist Amount. Groups 7 to 12 hold eight more parameters for the same channels.

The rack starts with the kit RING CLAP. Pick another kit in the plugin window and Live saves it with your set. The pad names in Live stay the same.

To mute one channel, use its Mute macro. The mute button on a pad has no effect, because all sound comes from the one plugin.

The rack was tested in Live 12.4.17 on Windows with Syd Drums 0.10.0. It has not been tested on a Push or on macOS yet.

The kits come from the free Nord Drum 2 banks by Clavia, Andreas Tilliander and Boska, see [docs/presets.md](../docs/presets.md).

## Build

`python scripts/make_ableton_rack.py ableton --kit "RING CLAP"` writes the rack from the preset banks in this repository. `--kit` takes the name of any built-in kit.
