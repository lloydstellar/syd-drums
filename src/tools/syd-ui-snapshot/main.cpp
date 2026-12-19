// Renders the plugin editor to a PNG without opening a window, and checks the processor:
//
//   syd-ui-snapshot out.png [scale] [options]   editor screenshot; scale is the pixel density (2 = HiDPI)
//       --page N     0 = KIT (default), 1..6 = channel page
//       --width W    editor width in logical pixels (default 1440; 1100 is a laptop size)
//       --mute N     mute channel N (1..6) first
//       --solo N     solo channel N (1..6) first
//       --noname N   clear channel N's name (1..6), to show the wave in its place
//       --hover      show a hovered control with its tooltip
//       --hover-on ID  the same for the control of host parameter ID, e.g. master_drive
//       --browser kits|sounds   the preset browser open on that tab (over the page of --page)
//       --entry N    with --browser: the cursor on the N-th entry of the list
//       --theme T    red, black or white (decision 21; default: the user's choice); not remembered
//       --kit B:I    load kit I (from 0) of built-in bank B (from 0) instead of the first one
//       --set ID=V   set a host parameter to a stored value first, e.g. c2_tone_decay=40 (repeatable)
//   syd-ui-snapshot --selftest                  parameters, state, kit load, block-size independence
//
// Built twice: syd-ui-snapshot (Syd Drums) and syd-ui-snapshot-single (Syd Drums Single).

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Presets.h"
#include "Randomizer.h"
#include "UserBank.h"
#include "common/Platform.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>

// Processors and USER banks live on the heap: a processor is about 200 KB (a bank about 90 KB),
// and Windows gives the main thread a 1 MB stack, which a handful of them in one function overflowed.
namespace
{
int failures = 0;

juce::String presetKitName(int bank, int index) { return presets::kitBanks()[size_t(bank)].kits[size_t(index)].kit.name; }

void check(bool ok, const juce::String& what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (!ok)
        ++failures;
}

void setParam(PluginProcessor& p, const juce::String& id, int value)
{
    auto* param = p.params.getParameter(id);
    param->setValueNotifyingHost(param->convertTo0to1(float(value)));
}

int getParam(PluginProcessor& p, const juce::String& id)
{
    auto* param = p.params.getParameter(id);
    return juce::roundToInt(param->convertFrom0to1(param->getValue()));
}

// Renders `seconds` of audio with the given host block sizes (cycled) and hits at fixed host
// positions. Returns each output channel in turn.
// state: a plugin state to restore first (nullptr: a fresh instance).
std::vector<float> renderLinear(int blockPattern, double rate, double seconds, const juce::MemoryBlock* state = nullptr)
{
    auto procOwner = std::make_unique<PluginProcessor>();
    auto& proc = *procOwner;
    if (state != nullptr)
        proc.setStateInformation(state->getData(), int(state->getSize()));
    proc.enableAllBuses();
    const std::vector<int> patterns[] = { { 512 }, { 1, 37, 480, 4096, 100, 13 }, { 64 } };
    const auto& sizes = patterns[blockPattern];
    proc.prepareToPlay(rate, 4096);
    const int64_t total = int64_t(rate * seconds);
    const int channels = proc.getTotalNumOutputChannels();
    std::vector<float> out(size_t(total) * size_t(channels));
    const int64_t hitsAt[] = { 0, 1, 4410, 9999, 20000, 20001, 33333, 47999 };
    int64_t pos = 0;
    size_t s = 0;
    double peak = 0;
    while (pos < total)
    {
        const int n = int(std::min<int64_t>(sizes[s++ % sizes.size()], total - pos));
        juce::AudioBuffer<float> buffer(channels, n);
        juce::MidiBuffer midi;
        int k = 0;
        for (const int64_t h : hitsAt)
        {
            if (h >= pos && h < pos + n)
                midi.addEvent(juce::MidiMessage::noteOn(1, 36 + (k % 6), juce::uint8(40 + 10 * k)), int(h - pos));
            ++k;
        }
        proc.processBlock(buffer, midi);
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < n; ++i)
            {
                out[size_t(c) * size_t(total) + size_t(pos + i)] = buffer.getSample(c, i);
                peak = std::max(peak, double(std::abs(buffer.getSample(c, i))));
            }
        pos += n;
    }
    if (blockPattern == 0 && state == nullptr)
        std::printf("  peak of the test render at %.0f Hz: %.4f; hits counted on channel 1: %u\n", rate, peak, proc.hitCount(0));
    return out;
}

int selfTest()
{
    std::printf("%s %s self test\n", JucePlugin_Name, JucePlugin_VersionString);

    // The USER bank and Interface.settings in a temporary folder, so the user's own files stay
    // untouched (UserBank::kTestDataDirVariable)
    const auto tmp = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("syd-selftest-data", "");
    tmp.createDirectory();
    tools::setEnv(UserBank::kTestDataDirVariable, tmp.getFullPathName().toRawUTF8());

    const auto missing = syd::EngineBridge::missingEngineFunctions();
    std::printf("  engine functions the bridge still stands in for: %s\n",
                missing.empty() ? "none" : juce::StringArray([&] { juce::StringArray a; for (auto& m : missing) a.add(m); return a; }()).joinIntoString(", ").toRawUTF8());

    auto procOwner = std::make_unique<PluginProcessor>();
    auto& proc = *procOwner;
    const int expected = PluginProcessor::kSingle ? 41 : 219;
    check(proc.getParameters().size() == expected, "host parameter count " + juce::String(proc.getParameters().size()));

    // names, IDs and list order
    if (auto* first = dynamic_cast<juce::AudioProcessorParameterWithID*>(proc.getParameters()[0]))
        check(first->getParameterID() == "master_level", "first parameter is master_level");
    const auto pitchId = PluginProcessor::kSingle ? juce::String("tone_pitch") : juce::String("c1_tone_pitch");
    auto* pitch = proc.params.getParameter(pitchId);
    check(pitch != nullptr && pitch->getName(100) == (PluginProcessor::kSingle ? "Tone Pitch" : "1 Tone Pitch"),
          pitchId + " is named " + (pitch ? pitch->getName(100) : juce::String("?")));
    check(pitch != nullptr && pitch->getName(8) == "PITCH", "short title of Tone Pitch is the label");
    check(pitch != nullptr && pitch->getCurrentValueAsText() == "C3 261.6 Hz", "Tone Pitch default reads " + pitch->getCurrentValueAsText());
    if (!PluginProcessor::kSingle)
    {
        const int quickStart = 5; // after the five globals
        auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(proc.getParameters()[quickStart]);
        check(p != nullptr && p->getParameterID() == "c1_tone_pitch", "channel 1 starts with the quick page");
        auto* solo = dynamic_cast<juce::AudioProcessorParameterWithID*>(proc.getParameters()[proc.getParameters().size() - 5]);
        check(solo != nullptr && solo->getParameterID() == "c6_solo", "channel 6 ends with c6_solo, before the master effects");
    }
    // the master effects come last, in signal order, with version hint 2; every other parameter has 1
    {
        const juce::StringArray masterIds { "master_compressor", "master_drive", "master_crunch", "master_transients" };
        const int at = proc.getParameters().size() - 4;
        for (int i = 0; i < 4; ++i)
        {
            auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(proc.getParameters()[at + i]);
            check(p != nullptr && p->getParameterID() == masterIds[i], masterIds[i] + " at the end of the list");
        }
        auto* transients = proc.params.getParameter("master_transients");
        check(transients != nullptr && transients->getCurrentValueAsText() == "OFF", "Master Transients default reads OFF");
        check(transients != nullptr && transients->getText(transients->convertTo0to1(70.0f), 32) == "-30%", "Master Transients shows -30%");
        auto* drive = proc.params.getParameter("master_drive");
        check(drive != nullptr && drive->getText(drive->convertTo0to1(35.0f), 32) == "35%", "Master Drive shows 35%");
    }
    for (auto* param : proc.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(param))
            if (withId->getVersionHint() != (withId->getParameterID().startsWith("master_") && withId->getParameterID() != "master_level" ? 2 : 1))
                check(false, withId->getParameterID() + " has the right version hint");

    // state round trip: parameters and setup
    const auto filterId = PluginProcessor::kSingle ? juce::String("noise_filter_type") : juce::String("c2_noise_filter_type");
    setParam(proc, pitchId, 77);
    setParam(proc, filterId, 4);
    setParam(proc, "echo_division", 7);
    proc.setSetup(PluginProcessor::kVelocityCurve, 0, 3);
    proc.setSetup(PluginProcessor::kChromatic, 0, 1);
    proc.setSetup(PluginProcessor::kMidiNote, 0, 50);
    proc.setSetup(PluginProcessor::kOutput, 0, 4);
    proc.setMidiChannel(10);
    proc.setChannelName(0, "  Low Kick\t"); // stored trimmed, without the tab, as typed
    juce::MemoryBlock state;
    proc.getStateInformation(state);
    {
        auto otherOwner = std::make_unique<PluginProcessor>();
        auto& other = *otherOwner;
        other.setStateInformation(state.getData(), int(state.getSize()));
        bool same = getParam(other, pitchId) == 77 && getParam(other, filterId) == 4 && getParam(other, "echo_division") == 7
                    && other.setup(PluginProcessor::kVelocityCurve, 0) == 3 && other.setup(PluginProcessor::kChromatic, 0) == 1
                    && other.setup(PluginProcessor::kMidiNote, 0) == 50 && other.midiChannel() == 10;
        if (!PluginProcessor::kSingle)
            same = same && other.setup(PluginProcessor::kOutput, 0) == 4;
        check(same, "state round trip (parameters and setup)");
        check(other.channelName(0) == "Low Kick" && other.channelName(1).isEmpty(),
              "state round trip keeps the channel name as typed");
        juce::MemoryBlock again;
        other.getStateInformation(again);
        check(again == state, "state is stable over a second round trip");

        // a state from before channel names: names come back empty, the rest loads
        auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
        if (auto* setupXml = xml != nullptr ? xml->getChildByName("SETUP") : nullptr)
            for (auto* c : setupXml->getChildIterator())
                c->removeAttribute("name");
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary(*xml, old);
        other.setChannelName(0, "SOMETHING");
        other.setStateInformation(old.getData(), int(old.getSize()));
        check(other.channelName(0).isEmpty() && getParam(other, pitchId) == 77, "a state without channel names loads with empty names");
    }

    // renaming: one undo step, cleaned and limited to 16 characters
    {
        auto pOwner = std::make_unique<PluginProcessor>();
        auto& p = *pOwner;
        p.undoable([&] { p.setChannelName(0, "Snare with a very long name"); });
        check(p.channelName(0) == "Snare with a ver" && p.canUndo(), "a rename is one undo step, cut to 16 characters");
        p.undoable([&] { p.setChannelName(0, p.channelName(0)); });
        p.undo();
        check(p.channelName(0).isEmpty() && !p.canUndo(), "undo of a rename restores the empty name (no step for an unchanged name)");
        p.redo();
        juce::Random rng(5);
        p.undoable([&] { p.loadChannel(0, randomizer::channel(p.currentKit().channels[0], rng), 0, false); });
        check(p.channelName(0) == "Snare with a ver", "a randomizer step keeps the channel name");
        p.undoable([&] { p.setChannelName(0, "   "); });
        check(p.channelName(0).isEmpty(), "an empty name clears it");
    }

    // kit load: every kit value arrives, the setup stays
    {
        Kit kit;
        kit.name = "TEST KIT";
        for (int ch = 0; ch < syd::kNumChannels; ++ch)
        {
            kit.channelNames[size_t(ch)] = ch == 2 ? juce::String() : "Drum " + juce::String(ch + 1);
            kit.channels[size_t(ch)][syd::Param::TonePitch] = 100 + ch;
            kit.channels[size_t(ch)][syd::Param::ToneWave] = 3 + ch;
            kit.channels[size_t(ch)][syd::Param::Level] = 40 - ch;
            kit.velocityCurve[size_t(ch)] = ch % 6;
        }
        kit.echoTempo = 200;
        proc.loadKit(kit);
        auto back = proc.currentKit();
        if (PluginProcessor::kSingle)
            for (int ch = 1; ch < syd::kNumChannels; ++ch)
            {
                back.channels[size_t(ch)] = kit.channels[size_t(ch)];
                back.velocityCurve[size_t(ch)] = kit.velocityCurve[size_t(ch)];
                back.channelNames[size_t(ch)] = kit.channelNames[size_t(ch)];
            }
        check(back == kit, "kit load and read back (channel names included)");
        check(proc.setup(PluginProcessor::kMidiNote, 0) == 50 && proc.midiChannel() == 10, "a kit load leaves the MIDI setup alone");
        const auto json = juce::JSON::toString(kit.toVar());
        const auto parsed = Kit::fromVar(juce::JSON::parse(json));
        check(parsed.has_value() && *parsed == kit, "kit JSON round trip (channel names included)");
        {
            // a kit from before channel names (a USER bank slot of an older version)
            auto v = kit.toVar();
            for (auto& c : *v["channels"].getArray())
                c.getDynamicObject()->removeProperty("name");
            const auto oldKit = Kit::fromVar(juce::JSON::parse(juce::JSON::toString(v)));
            bool empty = oldKit.has_value();
            for (int ch = 0; empty && ch < syd::kNumChannels; ++ch)
                empty = oldKit->channelNames[size_t(ch)].isEmpty() && oldKit->channels[size_t(ch)][syd::Param::TonePitch] == 100 + ch;
            check(empty, "a kit without channel names loads with empty names");
        }

        // import path: an .nd2p written by the core, parsed and loaded as a kit
        syd::Program program;
        program.channels = kit.channels;
        const auto bytes = syd::writeNd2p(program, 321);
        const auto r = syd::parseNd2p(bytes.data(), bytes.size());
        auto imported = Kit::fromProgram(r.program, "IMPORTED");
        check(r.ok && r.warnings.empty() && imported.echoTempo == 321
                  && imported.channels[0][syd::Param::TonePitch] == 100 && imported.channels[5][syd::Param::ToneWave] == 8,
              ".nd2p import keeps the values and takes the echo tempo");
        check(std::all_of(imported.channelNames.begin(), imported.channelNames.end(), [](const auto& n) { return n.isEmpty(); }),
              ".nd2p import has no channel names");
        proc.loadKit(imported);
        check(proc.currentKit().echoTempo == 321 && proc.kitName() == "IMPORTED", "imported kit loads");
    }

    // built-in presets (docs/presets.md): the banks parse, names are unique, everything loads unchanged
    {
        auto readBack = [&proc](const Kit& kit)
        {
            auto back = proc.currentKit();
            for (int ch = PluginProcessor::kChannels; ch < syd::kNumChannels; ++ch) // Single holds channel 1 only
            {
                back.channels[size_t(ch)] = kit.channels[size_t(ch)];
                back.velocityCurve[size_t(ch)] = kit.velocityCurve[size_t(ch)];
                back.channelNames[size_t(ch)] = kit.channelNames[size_t(ch)];
            }
            return back;
        };
        bool factory = false;
        for (const auto& bank : presets::kitBanks())
        {
            std::set<juce::String> names;
            bool same = true, channelNames = true;
            for (const auto& e : bank.kits)
            {
                names.insert(e.kit.name);
                std::set<juce::String> inKit;
                for (const auto& n : e.kit.channelNames)
                {
                    channelNames = channelNames && n.isNotEmpty() && n.length() <= Kit::kMaxChannelName;
                    inKit.insert(n);
                }
                channelNames = channelNames && inKit.size() == e.kit.channelNames.size();
                proc.loadKit(e.kit);
                same = same && readBack(e.kit) == e.kit;
            }
            check(!bank.kits.empty() && names.size() == bank.kits.size(),
                  bank.name + " bank: " + juce::String(int(bank.kits.size())) + " kits with unique names");
            check(channelNames, bank.name + " bank: every channel has a name, unique within its kit");
            check(same, bank.name + " bank: every kit loads and reads back unchanged");
            if (bank.name == "FACTORY")
                factory = bank.kits.size() == 200;
        }
        check(presets::kitBanks().size() == 2 && factory, "FACTORY (200 kits) and TECHNO/ELECTRO are built in");

        const auto& list = presets::channelPresets();
        std::set<juce::String> names;
        bool same = true;
        const int ch = PluginProcessor::kChannels - 1;
        for (const auto& p : list)
        {
            names.insert(p.name);
            proc.loadChannel(ch, p.params, p.velocityCurve, true, p.channelName);
            const auto kit = proc.currentKit();
            same = same && p.channelName.isNotEmpty() && kit.channelNames[size_t(ch)] == p.channelName;
            for (const auto& info : syd::paramTable())
                if (info.id != syd::Param::EchoBpm)
                    same = same && kit.channels[size_t(ch)][info.id] == p.params[info.id];
            same = same && kit.velocityCurve[size_t(ch)] == p.velocityCurve;
        }
        check(!list.empty() && names.size() == list.size(),
              juce::String(int(list.size())) + " channel presets with unique names in " + juce::String(int(presets::channelCategories().size())) + " types");
        check(same, "every channel preset loads unchanged, with its channel name");
    }

#if !SYD_SINGLE
    // USER bank with channel names, in the temporary data folder
    {
        const bool private_ = UserBank::file().isAChildOf(tmp);
        check(private_, "the USER bank is in the test folder: " + UserBank::file().getFullPathName());
        if (private_) // never write to the real USER bank
        {
            Kit k;
            k.name = "NAMED";
            k.channelNames = { "Kick", "", "Hat cl", "TOM 1", "Tom 2", "Zap!" };
            k.channels[0][syd::Param::TonePitch] = 42;
            auto bank = std::make_unique<UserBank>();
            bank->store(3, k);
            auto again = std::make_unique<UserBank>();
            check(again->kit(3).channelNames == k.channelNames && again->kit(3).channels[0][syd::Param::TonePitch] == 42,
                  "USER bank round trip keeps the channel names");

            // a bank file from before channel names
            auto v = k.toVar();
            for (auto& c : *v["channels"].getArray())
                c.getDynamicObject()->removeProperty("name");
            auto* root = new juce::DynamicObject();
            root->setProperty("format", "Syd Drums user bank");
            root->setProperty("version", 1);
            root->setProperty("slots", juce::Array<juce::var> { v });
            UserBank::file().replaceWithText(juce::JSON::toString(juce::var(root)));
            auto older = std::make_unique<UserBank>();
            const auto o = older->kit(0);
            check(o.name == "NAMED" && o.channels[0][syd::Param::TonePitch] == 42
                      && std::all_of(o.channelNames.begin(), o.channelNames.end(), [](const auto& n) { return n.isEmpty(); }),
                  "an older USER bank file loads with empty channel names");
        }
    }
#endif

    // undo and redo of an edit, a randomizer step, audition
    {
        auto pOwner = std::make_unique<PluginProcessor>();
        auto& p = *pOwner;
        const auto decayId = PluginProcessor::kSingle ? juce::String("tone_decay") : juce::String("c1_tone_decay");
        const int before = getParam(p, decayId);
        p.beginEdit();
        setParam(p, decayId, before == 10 ? 11 : 10);
        p.endEdit();
        const int after = getParam(p, decayId);
        check(p.canUndo() && !p.canRedo(), "an edit becomes one undo step");
        p.undo();
        check(getParam(p, decayId) == before && p.canRedo(), "undo restores the value");
        p.redo();
        check(getParam(p, decayId) == after, "redo applies it again");

        juce::Random rng(1234);
        const auto current = p.currentKit().channels[0];
        bool keeps = true, changes = false;
        for (int i = 0; i < 20; ++i)
        {
            const auto r = randomizer::channel(current, rng);
            keeps = keeps && r[syd::Param::Level] == current[syd::Param::Level] && r[syd::Param::Pan] == current[syd::Param::Pan];
            changes = changes || r[syd::Param::ToneWave] != current[syd::Param::ToneWave] || r[syd::Param::TonePitch] != current[syd::Param::TonePitch];
        }
        check(keeps && changes, "the randomizer changes the sound and keeps Level and Pan");

        p.prepareToPlay(48000.0, 512);
        const auto hits = p.hitCount(0);
        p.audition(0);
        juce::AudioBuffer<float> buffer(p.getTotalNumOutputChannels(), 512);
        juce::MidiBuffer midi;
        for (int i = 0; i < 4; ++i)
            p.processBlock(buffer, midi);
        check(p.hitCount(0) == hits + 1, "audition plays the channel once");
    }

    // RANDOM KIT names the kit "RANDOM KIT", without a bank position or changed mark; the name
    // and the reference are saved, undo brings the preset back, and the arrows step on from it
    // (the USER bank above holds a kit now, so this also makes the editor with a stored USER kit)
    if (!PluginProcessor::kSingle && !presets::kitBanks().empty())
    {
        auto pOwner = std::make_unique<PluginProcessor>();
        auto& p = *pOwner;
        p.undoable([&]
        {
            p.loadKit(presets::kitBanks()[0].kits[3].kit);
            p.setPresetRef({ 0, 3 });
        });
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
        auto* ed = dynamic_cast<PluginEditor*>(editor.get());
        ed->randomKit();
        const auto ref = p.presetRef();
        check(p.kitName() == PluginProcessor::kRandomKitName && ref.random && ref.bank == 0 && ref.index == 3,
              "RANDOM KIT names the kit RANDOM KIT and keeps the preset it started from (" + p.kitName() + ")");
        juce::MemoryBlock state;
        p.getStateInformation(state);
        auto otherOwner = std::make_unique<PluginProcessor>();
        auto& other = *otherOwner;
        other.setStateInformation(state.getData(), int(state.getSize()));
        check(other.kitName() == PluginProcessor::kRandomKitName && other.presetRef() == ref, "the name RANDOM KIT is saved in the state");
        p.undo();
        check(p.kitName() == presetKitName(0, 3) && !p.presetRef().random && p.presetRef().bank == 0 && p.presetRef().index == 3,
              "undo brings back the preset's name and place (" + p.kitName() + ")");
        p.redo();
        check(p.kitName() == PluginProcessor::kRandomKitName && p.presetRef().random, "redo makes it RANDOM KIT again");
        // a random channel keeps the kit name
        juce::Random rng(7);
        p.undoable([&] { p.loadChannel(2, randomizer::channel(p.currentKit().channels[2], rng), 0, false); });
        check(p.kitName() == PluginProcessor::kRandomKitName, "a random channel keeps the kit name");
        editor.reset();
    }

    // the fonts and the logo are freed with the last editor, not when the host unloads the
    // plugin binary (that crashed hosts on Windows, ui::LookAndFeel)
    {
        auto pOwner = std::make_unique<PluginProcessor>(), otherOwner = std::make_unique<PluginProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(pOwner->createEditor());
        std::unique_ptr<juce::AudioProcessorEditor> second(otherOwner->createEditor());
        check(ui::resourcesLoaded(), "an open editor keeps the fonts and the logo loaded");
        editor.reset();
        check(ui::resourcesLoaded(), "the fonts and the logo stay while another editor is open");
        second.reset();
        check(!ui::resourcesLoaded(), "the fonts and the logo are freed with the last editor");
    }

    // decision 24: master effects stored with kits and USER sounds, loaded while KEEP MASTER FX is off
    {
        const Kit::MasterFx fx { 40, 60, 0, 150 };
        auto setFx = [](PluginProcessor& p, const Kit::MasterFx& v)
        {
            for (size_t i = 0; i < v.size(); ++i)
                setParam(p, juce::String(syd::host::masterParams()[i].key.data(), syd::host::masterParams()[i].key.size()), v[i]);
        };
        auto fxOf = [](const PluginProcessor& p) { return p.currentKit().masterFx; };

        Kit kit = presets::kitBanks()[0].kits[5].kit;
        kit.masterFx = fx;
        const auto parsed = Kit::fromVar(juce::JSON::parse(juce::JSON::toString(kit.toVar())));
        check(parsed.has_value() && parsed->masterFx == fx, "a kit's master effects survive the JSON round trip");
        auto noFx = kit.toVar();
        for (const auto& d : syd::host::masterParams())
            noFx.getDynamicObject()->removeProperty(juce::Identifier(juce::String(d.key.data(), d.key.size())));
        const auto old = Kit::fromVar(noFx);
        check(old.has_value() && old->masterFx == Kit::masterFxOff(), "a kit stored without master effects has them all OFF");

        auto pOwner = std::make_unique<PluginProcessor>();
        auto& p = *pOwner;
        check(p.keepMasterFx(), "KEEP MASTER FX is on in a new instance");
        const Kit::MasterFx mine { 10, 0, 30, 100 };
        setFx(p, mine);
        p.loadKit(kit);
        check(fxOf(p) == mine, "with KEEP MASTER FX on a kit load leaves the master effects alone");
        p.setKeepMasterFx(false);
        p.undoable([&] { p.loadKit(kit); });
        check(fxOf(p) == fx, "with KEEP MASTER FX off a kit load brings the kit's master effects");
        p.undo();
        check(fxOf(p) == mine, "undo of that kit load brings the master effects back");
        p.loadKit(presets::kitBanks()[0].kits[0].kit);
        check(fxOf(p) == Kit::masterFxOff(), "with KEEP MASTER FX off a built-in kit turns the master effects off");

        // the setting is saved; a restored state takes its master effects from the state, not a kit
        setFx(p, fx);
        juce::MemoryBlock st;
        p.getStateInformation(st);
        auto qOwner = std::make_unique<PluginProcessor>();
        qOwner->setStateInformation(st.getData(), int(st.getSize()));
        check(!qOwner->keepMasterFx() && fxOf(*qOwner) == fx, "KEEP MASTER FX off and the master effects come back with the state");

        // a project saved by 0.10.0: its state is this one without keepMasterFx (the state format
        // did not change otherwise). It loads with KEEP MASTER FX on and sounds exactly as before.
        p.setKeepMasterFx(true);
        p.loadKit(kit);
        setFx(p, mine);
        juce::MemoryBlock now;
        p.getStateInformation(now);
        auto xml = juce::AudioProcessor::getXmlFromBinary(now.getData(), int(now.getSize()));
        if (auto* setupXml = xml != nullptr ? xml->getChildByName("SETUP") : nullptr)
            setupXml->removeAttribute("keepMasterFx");
        juce::MemoryBlock legacy;
        juce::AudioProcessor::copyXmlToBinary(*xml, legacy);
        auto rOwner = std::make_unique<PluginProcessor>();
        rOwner->setStateInformation(legacy.getData(), int(legacy.getSize()));
        check(rOwner->keepMasterFx() && fxOf(*rOwner) == mine && rOwner->currentKit().channels[0].v == p.currentKit().channels[0].v,
              "a 0.10.0 state loads with KEEP MASTER FX on and its own master effects");
        check(renderLinear(1, 48000.0, 1.0, &legacy) == renderLinear(1, 48000.0, 1.0, &now),
              "a 0.10.0 state renders bit for bit like the same state saved now (master effects on)");

#if SYD_SINGLE
        // USER sounds: stored in the test folder, read back, loaded with their master effects
        UserSounds::Entry e;
        e.name = "my deep kick";
        e.channelName = "My Deep Kick";
        e.params = kit.channels[0];
        e.velocityCurve = 2;
        e.masterFx = fx;
        p.userSounds.store(7, e);
        UserSounds other;
        const auto back = other.sound(7);
        check(back.name == "MY DEEP KICK" && back.channelName == "My Deep Kick" && back.params.v == e.params.v && back.velocityCurve == 2
                  && back.masterFx == fx && other.isInit(0) && other.firstInit() == 0,
              "a USER sound is stored and read back with its name, channel name and master effects");
        p.setKeepMasterFx(true);
        setFx(p, mine);
        p.loadChannel(0, back.params, back.velocityCurve, true, back.channelName, back.masterFx);
        check(fxOf(p) == mine && p.channelName(0) == "My Deep Kick", "with KEEP MASTER FX on a USER sound leaves the master effects alone");
        p.setKeepMasterFx(false);
        p.loadChannel(0, back.params, back.velocityCurve, true, back.channelName, back.masterFx);
        check(fxOf(p) == fx, "with KEEP MASTER FX off a USER sound brings its master effects");
#endif
    }

    // outputs in one step and the default setup for new instances (Syd Drums)
    if (!PluginProcessor::kSingle)
    {
        using PP = PluginProcessor;
        auto pOwner = std::make_unique<PP>();
        auto& p = *pOwner;
        p.routeChannels(true);
        bool own = true;
        for (int ch = 0; ch < 6; ++ch)
            own = own && p.setup(PP::kOutput, ch) == ch + 1;
        p.routeChannels(false);
        bool main = true;
        for (int ch = 0; ch < 6; ++ch)
            main = main && p.setup(PP::kOutput, ch) == 0;
        check(own && main, "each channel to its own output, and all back to MAIN");

        juce::MemoryBlock plain; // a state with the standard setup, saved before any default
        p.getStateInformation(plain);
        check(!PP::hasDefaultSetup(), "no default setup to begin with");
        p.routeChannels(true);
        p.setSetup(PP::kMidiNote, 2, 60);
        p.setSetup(PP::kChromatic, 4, 1);
        p.setMidiChannel(10);
        p.saveSetupAsDefault();
        auto qOwner = std::make_unique<PP>();
        auto& q = *qOwner;
        check(PP::hasDefaultSetup() && q.setup(PP::kOutput, 5) == 6 && q.setup(PP::kMidiNote, 2) == 60 && q.setup(PP::kChromatic, 4) == 1
                  && q.midiChannel() == 10 && q.setup(PP::kVelocityCurve, 0) == 0,
              "a new instance starts with the default setup");
        q.setStateInformation(plain.getData(), int(plain.getSize()));
        check(q.setup(PP::kOutput, 5) == 0 && q.setup(PP::kMidiNote, 2) == 38 && q.midiChannel() == 0,
              "a project's state brings its own setup, not the default one");
        auto xml = juce::AudioProcessor::getXmlFromBinary(plain.getData(), int(plain.getSize()));
        xml->removeChildElement(xml->getChildByName("SETUP"), true);
        juce::MemoryBlock bare;
        juce::AudioProcessor::copyXmlToBinary(*xml, bare);
        auto rOwner = std::make_unique<PP>();
        rOwner->setStateInformation(bare.getData(), int(bare.getSize()));
        check(rOwner->setup(PP::kOutput, 5) == 0 && rOwner->setup(PP::kMidiNote, 2) == 38,
              "a state without setup gets the standard setup, as before");
        PP::clearDefaultSetup();
        auto sOwner = std::make_unique<PP>();
        check(!PP::hasDefaultSetup() && sOwner->setup(PP::kOutput, 5) == 0 && sOwner->setup(PP::kMidiNote, 2) == 38,
              "after clearing it, new instances start with the standard setup again");
    }

    // latency per host rate
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        auto pOwner = std::make_unique<PluginProcessor>();
        auto& p = *pOwner;
        p.prepareToPlay(rate, 512);
        std::printf("  latency at %6.0f Hz: %d samples (%.3f ms)\n", rate, p.getLatencySamples(), 1000.0 * p.getLatencySamples() / rate);
    }

    // the output does not depend on the host block size
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        const auto a = renderLinear(0, rate, 1.2);
        const auto b = renderLinear(1, rate, 1.2);
        const auto c = renderLinear(2, rate, 1.2);
        check(a == b && a == c, "block size independence at " + juce::String(rate, 0) + " Hz");
    }

    tools::unsetEnv(UserBank::kTestDataDirVariable);
    tmp.deleteRecursively();
    std::printf(failures == 0 ? "self test passed\n" : "%d self test checks failed\n", failures);
    return failures == 0 ? 0 : 1;
}
} // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0); // every line reaches the log, even before a crash
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String arg = argc > 1 ? argv[1] : "ui.png";
    if (arg == "--selftest")
        return selfTest();

    float scale = 1.0f;
    int page = 0, width = 1440, mute = 0, solo = 0, noname = 0, browser = -1, entry = -1;
    bool hover = false;
    juce::String hoverId;
    juce::String themeName; // empty: the theme the user chose last
    int kitBank = -1, kitIndex = 0;
    juce::StringArray sets;
    for (int i = 2; i < argc; ++i)
    {
        const juce::String a = argv[i];
        if (a == "--page" && i + 1 < argc)
            page = juce::String(argv[++i]).getIntValue();
        else if (a == "--width" && i + 1 < argc)
            width = juce::String(argv[++i]).getIntValue();
        else if (a == "--mute" && i + 1 < argc)
            mute = juce::String(argv[++i]).getIntValue();
        else if (a == "--solo" && i + 1 < argc)
            solo = juce::String(argv[++i]).getIntValue();
        else if (a == "--noname" && i + 1 < argc)
            noname = juce::String(argv[++i]).getIntValue();
        else if (a == "--hover")
            hover = true;
        else if (a == "--hover-on" && i + 1 < argc)
        {
            hover = true;
            hoverId = argv[++i];
        }
        else if (a == "--browser" && i + 1 < argc)
            browser = juce::String(argv[++i]) == "sounds" ? 1 : 0;
        else if (a == "--entry" && i + 1 < argc)
            entry = juce::String(argv[++i]).getIntValue();
        else if (a == "--theme" && i + 1 < argc)
            themeName = argv[++i];
        else if (a == "--kit" && i + 1 < argc)
        {
            const juce::String k = argv[++i];
            kitBank = k.upToFirstOccurrenceOf(":", false, false).getIntValue();
            kitIndex = k.fromFirstOccurrenceOf(":", false, false).getIntValue();
        }
        else if (a == "--set" && i + 1 < argc)
            sets.add(argv[++i]);
        else if (a.getFloatValue() > 0.0f)
            scale = a.getFloatValue();
    }

    auto procOwner = std::make_unique<PluginProcessor>();
    auto& proc = *procOwner;
    proc.prepareToPlay(48000.0, 512);
    // a real kit, so the snapshot shows real values
    if (PluginProcessor::kSingle && !presets::channelPresets().empty())
    {
        const auto& cp = presets::channelPresets().front();
        proc.loadChannel(0, cp.params, cp.velocityCurve, true, cp.channelName);
        proc.setPresetRef({ PluginProcessor::kChannelPresets, 0 });
    }
    else if (!presets::kitBanks().empty())
    {
        proc.loadKit(presets::kitBanks().front().kits.front().kit);
        proc.setPresetRef({ 0, 0 });
    }
    if (kitBank >= 0 && kitBank < int(presets::kitBanks().size()))
    {
        const auto& bank = presets::kitBanks()[size_t(kitBank)];
        const int index = juce::jlimit(0, int(bank.kits.size()) - 1, kitIndex);
        proc.loadKit(bank.kits[size_t(index)].kit);
        proc.setPresetRef({ kitBank, index });
    }
    for (const auto& s : sets)
        setParam(proc, s.upToFirstOccurrenceOf("=", false, false).trim(), s.fromFirstOccurrenceOf("=", false, false).getIntValue());
    if (mute >= 1 && mute <= PluginProcessor::kChannels && !PluginProcessor::kSingle)
        setParam(proc, "c" + juce::String(mute) + "_mute", 1);
    if (solo >= 1 && solo <= PluginProcessor::kChannels && !PluginProcessor::kSingle)
        setParam(proc, "c" + juce::String(solo) + "_solo", 1);
    if (noname >= 1 && noname <= PluginProcessor::kChannels)
        proc.setChannelName(noname - 1, {});
    juce::AudioBuffer<float> buffer(proc.getTotalNumOutputChannels(), 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 36, juce::uint8(100)), 0);
    proc.processBlock(buffer, midi);

    std::unique_ptr<juce::AudioProcessorEditor> editor(proc.createEditor());
    auto* ed = dynamic_cast<PluginEditor*>(editor.get());
    editor->setSize(width, juce::roundToInt(width * 900.0 / 1440.0));
    if (ed != nullptr)
    {
        if (themeName.isNotEmpty())
            ed->selectTheme(ui::theme::fromKey(themeName), false);
        ed->showPage(page);
        if (browser >= 0)
            ed->openBrowser(browser, juce::jmax(0, page - 1));
        ed->snapshotDemo(hover, entry, hoverId);
    }
    const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, scale > 0.0f ? scale : 1.0f);
    juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile(arg);
    file.deleteFile();
    juce::FileOutputStream stream(file);
    juce::PNGImageFormat png;
    if (!stream.openedOk() || !png.writeImageToStream(image, stream))
    {
        std::fprintf(stderr, "could not write %s\n", file.getFullPathName().toRawUTF8());
        return 1;
    }
    std::printf("%s (%d x %d)\n", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    return 0;
}
