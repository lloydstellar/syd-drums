# Syd Drums Rack for Ableton Live and Push

A Drum Rack preset with one Syd Drums in it. The pads C1 to F1 play channels 1 to 6.

Download: [Syd Drums Rack.adg](https://github.com/lloydstellar/syd-drums/raw/main/ableton/Syd%20Drums%20Rack.adg)

You need Ableton Live 12.4 or later and the VST3 of [Syd Drums](https://lloydstellar.nl/syd-drums.html). The rack does not contain the plugin. On a Push 3 Standalone, connect it to a computer that runs Live, because plugins do not run on the Push itself.

## Install

1. Install Syd Drums and let Live rescan its plugins.
2. Drag `Syd Drums Rack.adg` into the User Library in Live's browser.
3. Drag the rack from the browser onto a MIDI track.

## Open the Syd Drums window

The plugin sits in a chain of its own, below the six drums, so it is easy to miss.

1. Click the track with Syd Drums Rack. The rack appears at the bottom of Live. If you don't see it, double-click the name of the track.
2. To the right of the pads is a list with the heading Chain: 1 Kick, 2 Clap, 3 Hat Cl and so on. If there is no list, click Show/Hide Chain List, the icon with the small lines in the narrow row of buttons on the left side of the rack.
3. Click the last name in that list, Syd Drums. You may have to scroll down to see it.
4. The Syd Drums device now shows up to the right of the list. Scroll to the right if it is out of view.
5. Click the wrench icon in the title bar of that device. The Syd Drums window opens.
6. At the top of the window, click 1 to 6 to change the sound of one drum, or KIT to see all six. The arrows next to the kit name step through the kits.

If you click a pad, or a chain such as 1 Kick, Live only shows "Drop an Instrument or Sample Here". That is normal: all six drums come from the one plugin in the chain Syd Drums.

## Controls

The macros are Mute 1 to 6, Master, Comp, Drive, Crunch, Transients, Echo Sync and Echo Division.

For the sound of a channel, select the chain Syd Drums in the rack. The plugin's parameters are ordered in groups of eight. Groups 1 to 6 are channels 1 to 6, with Tone Pitch, Tone Bend, Tone Decay, Mix, Noise Filter Freq, Noise Decay, Click Level and Dist Amount. Groups 7 to 12 hold eight more parameters for the same channels.

The rack starts with the kit RING CLAP. Pick another kit in the plugin window and Live saves it with your set. The pad names in Live stay the same.

To mute one channel, use its Mute macro. The mute button on a pad has no effect, because all sound comes from the one plugin.

The rack was tested in Live 12.4.17 on Windows with Syd Drums 0.10.0. It has also been used with a Push 2 on a Mac.

The kits come from the free Nord Drum 2 banks by Clavia, Andreas Tilliander and Boska, see [docs/presets.md](../docs/presets.md).

## Build

`python scripts/make_ableton_rack.py ableton --kit "RING CLAP"` writes the rack from the preset banks in this repository. `--kit` takes the name of any built-in kit.
