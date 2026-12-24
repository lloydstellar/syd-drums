#!/usr/bin/env python3
"""Build the Ableton Live Drum Rack for Syd Drums (.adg, gzipped XML).

One Syd Drums with all six voices sits on a chain that receives every note. Six
named pads (C1 to F1) play its voices 1 to 6. The plugin's parameters are ordered in
banks of eight for Push: bank 1 to 6 are voice 1 to 6 (the KIT page of the plugin), bank
7 to 12 the same voices again.

The macros only hold settings that a kit does not contain: mute per voice and the master
settings. When a set opens, Live writes the macro positions to the plugin, so a macro on
pitch or decay would undo a kit the user picked in the plugin.

Usage: make_ableton_rack.py OUT_DIR [--kit "RING CLAP"]
"""
import argparse
import gzip
import json
import pathlib
import re
import struct
import sys
from xml.sax.saxutils import quoteattr

ROOT = pathlib.Path(__file__).resolve().parent.parent
PRESETS = ROOT / "src" / "plugin" / "presets"
BANKS = ("factory", "techno-electro")
MIN_LIVE = ("12.0_12402", "Ableton Live 12.4")
NOTE_C1 = 36
KIT_CREDIT = "Built-in kits are based on the free Nord Drum 2 banks by Clavia, Andreas Tilliander and Boska."

# The voice parameters in Live and on Push, one bank of eight per voice and line.
VOICE_BANKS = [
    "tone_pitch tone_bend tone_decay mix noise_filter_freq noise_decay click_level dist_amount",
    "level pan tone_wave tone_spectra tone_timbre tone_punch noise_filter_type echo_amount",
]
# macro name, parameter, value (0..1)
MACROS = [(f"Mute {i}", f"c{i}_mute", 0.0) for i in range(1, 7)] + [
    ("Master", "master_level", 1.0),
    ("Comp", "master_compressor", 0.0),
    ("Drive", "master_drive", 0.0),
    ("Crunch", "master_crunch", 0.0),
    ("Transients", "master_transients", 0.5),
    ("Echo Sync", "echo_sync", 1.0),
    ("Echo Division", "echo_division", 2 / 10),
]
ALL_NOTES = 128  # stored as 0


def param_order():
    """Parameter keys in host order, read from ParamSpec.cpp and Params.cpp."""
    spec = (ROOT / "src/plugin/ParamSpec.cpp").read_text(encoding="utf-8")
    table = (ROOT / "src/core/Params.cpp").read_text(encoding="utf-8")
    keys = dict(re.findall(r"Param::(\w+)\s*,[^{}]*?\"([a-z_0-9]+)\"", table))
    body = spec[spec.index("channelParams()"):spec.index("globalParams()")]
    channel = []
    for enum, direct in re.findall(r"stored\(Param::(\w+)|ParamDef \{ \w+, \d+, \"(\w+)\"", body):
        channel.append(direct or keys[enum])
    return channel


def param_id(string_id):
    """The VST3 parameter ID JUCE derives from a string ID (String::hashCode without the sign bit)."""
    h = 0
    for c in string_id:
        h = (31 * h + ord(c)) & 0xFFFFFFFF
    return h & 0x7FFFFFFF


def uid_fields(plugin_code):
    raw = bytes.fromhex("ABCDEF019182FAEB") + b"Lstl" + plugin_code
    return struct.unpack(">4i", raw)


def node(tag, value):
    return f"<{tag} Value={quoteattr(str(value))} />"


def plugin_state(root_tag, params, preset_name, channels):
    """The state getStateInformation writes: JUCE's binary XML header and the XML."""
    xml = [f'<?xml version="1.0" encoding="UTF-8"?> <{root_tag} stateVersion="1" kitName={quoteattr(preset_name)}>']
    xml += [f'<PARAM id="{k}" value="{float(v)}"/>' for k, v in params]
    xml.append('<SETUP midiChannel="0">')
    for i, c in enumerate(channels, 1):
        xml.append(f'<CHANNEL index="{i}" midiNote="{NOTE_C1 + i - 1}" velocityCurve="{c.get("velocity_curve", 0)}" '
                   f'chromatic="0" chromaticChannel="{i}" output="0" name={quoteattr(c.get("name", ""))}/>')
    xml.append(f"</SETUP></{root_tag}>")
    data = "".join(xml).encode("utf-8")
    return struct.pack("<II", 0x21324356, len(data)) + data + b"\0"


def vst3_preset(name, code, state, param_ids, macro_of):
    settings = []
    for i, pid in enumerate(param_ids):
        macro = macro_of.get(pid, -1)
        rng = "<MidiControllerRange />"
        if macro >= 0:
            rng = ('<MidiControllerRange><MidiControllerRange Id="0"><Min Value="0" /><Max Value="1" />'
                   "</MidiControllerRange></MidiControllerRange>")
        settings.append(f'<PluginParameterSettings Id="{i}">{node("Index", i)}{node("VisualIndex", i)}'
                        f'{node("ParameterId", param_id(pid))}{node("Type", "PluginFloatParameter")}'
                        f'{node("MacroControlIndex", macro)}{rng}{node("LomId", 0)}</PluginParameterSettings>')
    uid = "".join(node(f"Fields.{i}", v) for i, v in enumerate(uid_fields(code)))
    return (f'<Vst3Preset Id="0">{node("OverwriteProtectionNumber", 3076)}{node("MpeEnabled", 0)}'
            f'<MpeSettings>{node("ZoneType", 0)}{node("FirstNoteChannel", 1)}{node("LastNoteChannel", 15)}</MpeSettings>'
            f'<ParameterSettings>{"".join(settings)}</ParameterSettings>{node("IsOn", "true")}'
            f'{node("PowerMacroControlIndex", -1)}<PowerMacroMappingRange>{node("Min", 64)}{node("Max", 127)}'
            f'</PowerMacroMappingRange>{node("IsFolded", "false")}{node("StoredAllParameters", "true")}'
            f'{node("DeviceLomId", 0)}{node("DeviceViewLomId", 0)}{node("IsOnLomId", 0)}'
            f'{node("ParametersListWrapperLomId", 0)}<Uid>{uid}</Uid>{node("DeviceType", 1)}'
            f'<ProcessorState>{state.hex().upper()}</ProcessorState><ControllerState />{node("Name", name)}'
            f"<PresetRef /></Vst3Preset>")


TARGETS = ('<AutomationTarget Id="0"><LockEnvelope Value="0" /></AutomationTarget>'
           '<ModulationTarget Id="0"><LockEnvelope Value="0" /></ModulationTarget>')


def continuous(tag, value, low, high):
    return (f'<{tag}>{node("LomId", 0)}{node("Manual", value)}<MidiControllerRange>{node("Min", low)}'
            f'{node("Max", high)}</MidiControllerRange>{TARGETS}</{tag}>')


def switch(tag):
    return (f'<{tag}>{node("LomId", 0)}{node("Manual", "true")}<AutomationTarget Id="0"><LockEnvelope Value="0" />'
            f'</AutomationTarget><MidiCCOnOffThresholds>{node("Min", 64)}{node("Max", 127)}'
            f"</MidiCCOnOffThresholds></{tag}>")


def device_head(user_name="", annotation=""):
    return (f'{node("LomId", 0)}{node("LomIdView", 0)}{node("IsExpanded", "true")}'
            f'{node("BreakoutIsExpanded", "false")}{switch("On")}{node("ModulationSourceCount", 0)}'
            '<ParametersListWrapper LomId="0" /><Pointee Id="0" />'
            f'{node("LastSelectedTimeableIndex", 0)}{node("LastSelectedClipEnvelopeIndex", 0)}'
            f'<LastPresetRef><Value /></LastPresetRef><LockedScripts />{node("IsFolded", "false")}'
            f'{node("ShouldShowPresetName", "true")}{node("UserName", user_name)}{node("Annotation", annotation)}'
            f'<SourceContext><Value /></SourceContext>{node("MpePitchBendUsesTuning", "true")}'
            f'{node("ViewData", "{}")}{node("OverwriteProtectionNumber", 3077)}')


MIXER = (f'<MixerPreset><AbletonDevicePreset Id="0">{node("OverwriteProtectionNumber", 3077)}<Device>'
         f'<AudioBranchMixerDevice Id="0">{device_head()}{switch("Speaker")}'
         f'{continuous("Volume", 1, 0.0003162277571, 1.99526238)}{continuous("Panorama", 0, -1, 1)}<SendInfos />'
         f'<RoutingHelper><Routable>{node("Target", "AudioOut/None")}{node("UpperDisplayString", "No Output")}'
         f'{node("LowerDisplayString", "")}<MpeSettings>{node("ZoneType", 0)}{node("FirstNoteChannel", 1)}'
         f'{node("LastNoteChannel", 15)}</MpeSettings>{node("MpePitchBendUsesTuning", "true")}</Routable>'
         f'{node("TargetEnum", 0)}</RoutingHelper><SendsListWrapper LomId="0" /></AudioBranchMixerDevice></Device>'
         "<PresetRef /></AbletonDevicePreset></MixerPreset>")


def branch(index, name, devices, note, sending, colour):
    # Live stores the pad's note as 128 - note.
    return (f'<DrumBranchPreset Id="{index}">{node("Name", name)}{node("IsSoloed", "false")}'
            f"<DevicePresets>{devices}</DevicePresets>{MIXER}<BranchSelectorRange>{node('Min', 0)}{node('Max', 0)}"
            f'{node("CrossfadeMin", 0)}{node("CrossfadeMax", 0)}</BranchSelectorRange>'
            f'{node("SessionViewBranchWidth", 55)}{node("DocumentColorIndex", colour)}{node("AutoColored", "false")}'
            f'{node("AutoColorScheme", 0)}<SourceContext /><ZoneSettings>{node("ReceivingNote", 128 - note)}'
            f'{node("SendingNote", sending)}{node("ChokeGroup", 0)}</ZoneSettings></DrumBranchPreset>')


def rack(name, annotation, macros, branches, colour):
    def per_macro(tag, values):
        return "".join(node(f"{tag}.{i}", v) for i, v in enumerate(values))

    names = [m[0] for m in macros] + [f"Macro {i}" for i in range(len(macros) + 1, 17)]
    values = [round(m[1] * 127, 4) for m in macros] + [0] * (16 - len(macros))
    false = ["false"] * 16
    device = "".join([
        '<DrumGroupDevice Id="0">', device_head(name, annotation), "<Branches />",
        node("IsBranchesListVisible", "true"), node("IsReturnBranchesListVisible", "false"),
        node("IsRangesEditorVisible", "false"), node("AreDevicesVisible", "true"), node("NumVisibleMacroControls", 16),
        "".join(continuous(f"MacroControls.{i}", v, 0, 127) for i, v in enumerate(values)),
        per_macro("MacroDisplayNames", names), per_macro("MacroDefaults", values), per_macro("MacroAnnotations", [""] * 16),
        per_macro("ForceDisplayGenericValue", false), node("AreMacroControlsVisible", "true"),
        node("IsAutoSelectEnabled", "true"), continuous("ChainSelector", 0, 0, 127),
        node("ChainSelectorRelativePosition", -1073741824), node("ViewsToRestoreWhenUnfolding", 0), "<ReturnBranches />",
        node("BranchesSplitterProportion", 0.5), node("ShowBranchesInSessionMixer", "false"),
        per_macro("MacroColor", [colour] * len(macros) + [-1] * (16 - len(macros))), node("LockId", 0),
        node("LockSeal", 0), '<ChainsListWrapper LomId="0" /><ReturnChainsListWrapper LomId="0" />',
        "<MacroVariations><MacroSnapshots /></MacroVariations>", per_macro("ExcludeMacroFromRandomization", ["true"] * 16),
        per_macro("ExcludeMacroFromSnapshots", false), node("AreMacroVariationsControlsVisible", "false"),
        node("ChainSelectorFilterMidiCtrl", "false"), node("RangeTypeIndex", 1), node("ShowsZonesInsteadOfNoteNames", "false"),
        node("IsMidiSectionVisible", "true"), node("AreSendsVisible", "false"), node("ArePadsVisible", "true"),
        node("PadScrollPosition", 19), '<DrumPadsListWrapper LomId="0" /><VisibleDrumPadsListWrapper LomId="0" />',
        "</DrumGroupDevice>",
    ])
    return ('<?xml version="1.0" encoding="UTF-8"?>\n'
            f'<Ableton MajorVersion="5" MinorVersion="{MIN_LIVE[0]}" SchemaChangeCount="1" Creator="{MIN_LIVE[1]}" '
            f'Revision=""><GroupDevicePreset>{node("OverwriteProtectionNumber", 3077)}<Device>{device}</Device><PresetRef />'
            f'<BranchPresets>{"".join(branches)}</BranchPresets><ReturnBranchPresets /></GroupDevicePreset></Ableton>\n')


def find_kit(name):
    for bank in BANKS:
        for kit in json.loads((PRESETS / f"{bank}.json").read_text(encoding="utf-8"))["kits"]:
            if kit["name"].lower() == name.lower():
                return kit
    sys.exit(f"no built-in kit called {name}")


def title(name):
    return " ".join(w if any(ch.isdigit() for ch in w) else w.capitalize() for w in name.split())


def build_rack(kit, order):
    params = [(f"c{i}_{k}", dict(c, mute=0, solo=0)[k]) for i, c in enumerate(kit["channels"], 1) for k in order]
    params += [("master_level", 127), ("noise_independent", 0), ("echo_sync", 1), ("echo_tempo", kit["echo_tempo"]),
               ("echo_division", 2), ("master_compressor", 0), ("master_drive", 0), ("master_crunch", 0),
               ("master_transients", 100)]
    shown = [f"c{i}_{k}" for bank in VOICE_BANKS for i in range(1, 7) for k in bank.split()]
    shown += ["echo_tempo"] + [p for _, p, _ in MACROS]
    state = plugin_state("SydDrums", params, kit["name"], kit["channels"])
    device = vst3_preset("Syd Drums", b"Sdrm", state, shown, {p: i for i, (_, p, _) in enumerate(MACROS)})
    branches = [branch(i, f"{i + 1} {title(c['name'])}", "", NOTE_C1 + i, NOTE_C1 + i, 14)
                for i, c in enumerate(kit["channels"])]
    branches.append(branch(6, "Syd Drums", device, ALL_NOTES, 60, 14))
    return rack("Syd Drums Rack", f"Kit: {kit['name']}. {KIT_CREDIT} Needs the free Syd Drums plugin (VST3): "
                "https://lloydstellar.nl/syd-drums.html",
                [(n, v) for n, _, v in MACROS], branches, 14)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", type=pathlib.Path)
    ap.add_argument("--kit", default="RING CLAP")
    ap.add_argument("--name", default="Syd Drums Rack", help="file name without .adg")
    args = ap.parse_args()
    kit, order = find_kit(args.kit), param_order()
    assert len(order) == 35, order
    xml = build_rack(kit, order)
    args.out.mkdir(parents=True, exist_ok=True)
    path = args.out / f"{args.name}.adg"
    path.write_bytes(gzip.compress(xml.encode("utf-8"), mtime=0))
    print(path)


if __name__ == "__main__":
    main()
