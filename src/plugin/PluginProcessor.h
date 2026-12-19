#pragma once

// One code base, two plugins (decision 17): Syd Drums (six channels, 219 host parameters, multi-out)
// and Syd Drums Single (channel 1 only, 41 host parameters, stereo out). SYD_SINGLE selects.
#ifndef SYD_SINGLE
#define SYD_SINGLE 0
#endif

#include "EngineBridge.h"
#include "Kit.h"
#include "MasterFx.h"
#include "ParamSpec.h"
#include "Resampler.h"
#include "UserBank.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>
#include <optional>
#include <vector>

// Plugin wrapper around the engine.
//
// Audio: the engine runs at 38,085.9375 Hz and syd::Resampler converts to the host rate with a
// fixed, reported latency. Engine time and host time are tied by the exact rational ratio: host
// sample h is engine time h * Fs / F_host. Note-ons start at the engine frame of their position
// in the block; parameter changes of a block take effect at the frame of the block's first sample,
// before any note of that block (effects-and-output.md 9, voice.md 4).
//
// State: the host parameters live in the AudioProcessorValueTreeState; the setup that is not a
// host parameter (MIDI notes, velocity curves, chromatic mode, outputs, MIDI channel) lives in
// atomics here and is saved in the same state, as are the kit and channel names. The audio thread compares both with what it last
// applied and passes the differences to the engine.
class PluginProcessor final : public juce::AudioProcessor
{
    // Display context per channel (filter type, noise mode, distortion type). Declared before
    // `params` because the parameters' text functions read it.
    struct DisplayRefs
    {
        std::array<std::array<std::atomic<float>*, 3>, syd::kNumChannels> raw {};
    } displayRefs_;

public:
    static constexpr bool kSingle = SYD_SINGLE != 0;
    static constexpr int kChannels = kSingle ? 1 : syd::kNumChannels; // channels with host parameters
    static constexpr int kOutputBuses = kSingle ? 1 : syd::kNumBuses;

    PluginProcessor();
    ~PluginProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processorLayoutsChanged() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Current kit"; } // presets come in the editor, not the host list
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState params;
#if SYD_SINGLE
    UserSounds userSounds; // decision 24
#else
    UserBank userBank;
#endif

    // String ID of a host parameter (parameters.md 5.2); ch = -1 for a global parameter.
    static juce::String paramId(int ch, const syd::host::ParamDef& def);

    // Message thread. A kit load is one state change: the audio thread takes all of its values at
    // the same engine frame, never half of them. Syd Drums Single takes channel 1 of the kit.
    // The kit's master effects are loaded only while KEEP MASTER FX is off.
    void loadKit(const Kit& kit);
    // One channel's sound (a channel preset), also one state change. The kit name stays.
    // asPreset: in Syd Drums Single a channel preset is the preset (the reference for the
    // "changed" mark); a randomizer step or a paste is not. name: the channel's new name
    // (empty clears it); without one the name stays, as for a randomizer step. masterFx: the
    // sound's master effects (Syd Drums Single only), loaded while KEEP MASTER FX is off.
    void loadChannel(int ch, const syd::ChannelParams& sound, int velocityCurve, bool asPreset = true,
                     std::optional<juce::String> name = std::nullopt, std::optional<Kit::MasterFx> masterFx = std::nullopt);

    // KEEP MASTER FX (decision 24): on, loading a kit or sound leaves the master effects as they
    // are (as in 0.10.0); off, they come from the kit or sound, OFF for one stored without them.
    // Part of the plugin state, on in a new instance and in a state from before 0.11.0. Not a
    // host parameter and not an undo step. Message thread.
    bool keepMasterFx() const { return keepMasterFx_; }
    void setKeepMasterFx(bool on);
    Kit currentKit() const;
    juce::String kitName() const;

    // Channel names (decision 19), message thread. Not host parameters. Stored as typed
    // (Kit::cleanChannelName), shown in capitals; empty means no name.
    juce::String channelName(int ch) const;
    void setChannelName(int ch, const juce::String& name); // wrap in undoable() for an undo step

    // Setup that is plugin state, not host parameters. Any thread.
    enum SetupField
    {
        kMidiNote,         // 0..127
        kVelocityCurve,    // 0..5, part of a kit
        kChromatic,        // 0..1
        kChromaticChannel, // 1..16
        kOutput,           // 0 = MAIN, 1..6 = OUT 1..6
        kNumSetupFields
    };
    int setup(SetupField f, int ch) const;
    void setSetup(SetupField f, int ch, int value);
    int midiChannel() const { return midiChannel_.load(); } // 0 = omni, 1..16
    void setMidiChannel(int ch);

    // Syd Drums: every channel to its own output (channel n to OUT n), or all to MAIN. Message thread.
    void routeChannels(bool ownOutputs);

    // The default setup (Syd Drums): the MIDI notes, chromatic settings, outputs and MIDI IN a new
    // instance starts with, per user, in "Default Setup.json" next to the USER bank. Without the
    // file a new instance starts as in 0.10 (notes 36 to 41, everything on MAIN, omni). A
    // restored state always brings its own setup. Message thread.
    void saveSetupAsDefault() const;
    static void clearDefaultSetup();
    static bool hasDefaultSetup();
    static juce::File defaultSetupFile();

    // MIDI learn: the next note-on sets the channel's MIDI Note. -1 disarms.
    void armLearn(int ch) { learnChannel_.store(ch); }
    int learnChannel() const { return learnChannel_.load(); }

    uint32_t hitCount(int ch) const { return hits_[size_t(juce::jlimit(0, syd::kNumChannels - 1, ch))].load(); }

    // Audition (decision 14): plays the channel at a medium velocity at the start of the next
    // audio block. Any thread.
    void audition(int ch);

    // Meters for the editor: the peak since the last call, as a fraction of full scale. A
    // channel's peak is taken after its EQ, before Level, Pan and Mute. takeClip is true when any
    // output reached full scale since the last call.
    float takeChannelPeak(int ch);
    float takeMainPeak();
    bool takeClip();

    // Where the current kit came from, for the preset browser: bank 0.. are the built-in kit
    // banks, kUserBank the USER bank, kChannelPresets a channel preset and kSounds a sound of the
    // sound library (both Syd Drums Single). bank -1: no preset (INIT, an import, a restored
    // state without one). random: the kit was made by RANDOM KIT after that preset; the header
    // then shows the kit name "RANDOM KIT" and the arrows step on from the preset.
    // kUserSounds: a USER sound of Syd Drums Single (decision 24).
    static constexpr int kUserBank = 100, kChannelPresets = 200, kSounds = 300, kUserSounds = 400;
    static inline const juce::String kRandomKitName { "RANDOM KIT" };
    int editorPage = 0; // the page the editor showed last (0 = KIT); message thread
    struct PresetRef
    {
        int bank = -1, index = -1;
        bool random = false;
        bool operator==(const PresetRef&) const = default;
    };

    // Undo and redo (decision 14) for edits, preset loads and randomizer steps. A snapshot holds
    // every host parameter, the velocity curves, the kit name, the channel names and the preset
    // reference. Message thread.
    struct Snapshot
    {
        std::vector<int> values;
        std::array<int, syd::kNumChannels> velocityCurve {};
        juce::String kitName;
        std::array<juce::String, syd::kNumChannels> channelNames {};
        PresetRef presetRef;
        bool operator==(const Snapshot&) const = default;
    };
    Snapshot snapshot() const;
    void restore(const Snapshot& s); // one state change
    void beginEdit();                // before a control changes a value (calls may nest)
    void endEdit();                  // after it: one undo step if anything changed
    template <class Fn>
    void undoable(Fn&& change) // a preset load, randomizer step or paste as one undo step
    {
        beginEdit();
        change();
        endEdit();
    }
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    void undo();
    void redo();

    PresetRef presetRef() const { return presetRef_; }
    void setPresetRef(PresetRef r) { presetRef_ = r; }
    // After RANDOM KIT (inside the same undoable step): the kit is named "RANDOM KIT" and marked
    // as not being a preset, while the reference keeps the preset the arrows step on from.
    void markRandomKit();

    // Preview for the preset browser: plays a sound (one hit at velocity 100 on channel 1) or a
    // kit (its channels one after another, 180 ms apart) on an engine of its own, mixed into the
    // main output at the Master level. It never touches the kit, the host parameters, the undo
    // history, the meters or the hit lights. Message thread: the engine is built and set up here
    // and handed to the audio thread through an atomic pointer; the audio thread neither
    // allocates nor locks for it, and hands finished previews back the same way to be freed
    // here. A new preview fades the playing one out in about 7 ms. Without a preview the audio
    // path is exactly as before (nothing is added).
    void previewSound(const syd::ChannelParams& sound, int velocityCurve);
    void previewKit(const Kit& kit);
    void stopPreview(); // fades out what plays
    bool previewPlaying() const { return previewPlaying_.load(); }
    void collectPreviews(); // frees finished previews; the calls above and the editor's timer call it
    // The kit as it was loaded or restored, the reference for the "changed" mark when the
    // preset itself can't be looked up.
    Kit baselineKit() const { return baselineKit_; }

private:
    struct HostParam
    {
        juce::RangedAudioParameter* param = nullptr;
        std::atomic<float>* raw = nullptr;
        int ch = -1; // -1 for a global parameter
        int target = 0;
    };

    struct Event
    {
        int64_t frame; // engine frame before which it applies
        int ch;        // -1: through the note map
        int note;
        int velocity;
        int midiChannel;
    };

    static BusesProperties makeBuses();
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    syd::host::DisplayContext displayContext(int ch) const;
    juce::RangedAudioParameter* storedParam(int ch, syd::Param p) const;
    void setParamValue(juce::RangedAudioParameter* p, int value);
    void setMasterFx(const Kit::MasterFx& fx);
    void resetSetup();       // notes 36 to 41, everything on MAIN, omni (the setup of 0.10)
    void loadDefaultSetup(); // from defaultSetupFile(), when there is one
    void beginStateChange() { ++stateSeq_; }
    void endStateChange() { ++stateSeq_; }

    struct PreviewVoice;
    PreviewVoice* makePreview(int hits) const;
    void publishPreview(PreviewVoice* v);
    int globalValue(int target) const; // a global host parameter's value, any thread

    // audio thread
    void syncState();
    void previewBlock(int64_t blockFrame, double bpm, bool tempoValid);
    void renderFrame();
    void queueEvent(const Event& e);

    syd::EngineBridge bridge_;
    syd::Resampler resampler_;
    syd::MasterFx masterFx_;                // on the main output, after the resampler (decision 23)
    syd::MasterFx::Settings masterSettings_; // from the host parameters, audio thread
    int64_t hostPos_ = 0;
    bool freshEngine_ = true; // until the first block after prepareToPlay has applied its settings

    std::vector<HostParam> hostParams_;
    std::vector<int> applied_, scratch_; // last applied values, values read this block
    std::array<std::array<juce::RangedAudioParameter*, syd::kNumStoredParams>, syd::kNumChannels> stored_ {};
    juce::RangedAudioParameter* echoTempo_ = nullptr;
    std::array<juce::RangedAudioParameter*, 4> masterFxParams_ {}; // in the order of Kit::MasterFx
    bool keepMasterFx_ = true;                              // message thread

    std::array<std::array<std::atomic<int>, syd::kNumChannels>, kNumSetupFields> setup_;
    std::array<std::array<int, syd::kNumChannels>, kNumSetupFields> appliedSetup_ {};
    std::atomic<int> midiChannel_ { 0 };
    int appliedMidiChannel_ = -1;
    std::atomic<int> learnChannel_ { -1 };
    std::array<std::atomic<bool>, syd::kNumBuses> busEnabled_ {};
    std::array<int, syd::kNumBuses> appliedBus_ {};
    // Host samples for which OUT n is still resampled after the last channel left it (its
    // resampler window still holds that channel's last frames); 0: nothing plays there.
    std::array<int, syd::kNumBuses> busHold_ {};
    std::array<std::atomic<uint32_t>, syd::kNumChannels> hits_ {};
    std::array<std::atomic<int>, syd::kNumChannels> auditions_ {};

    // meters: running peaks on the audio thread, published at the end of each block
    syd::FrameTaps taps_ {};
    std::array<int64_t, syd::kNumChannels> chPeakRun_ {};
    int64_t mainPeakRun_ = 0;
    bool clipRun_ = false;
    std::array<std::atomic<float>, syd::kNumChannels> chPeak_ {};
    std::atomic<float> mainPeak_ { 0.0f };
    std::atomic<bool> clip_ { false };

    // undo (message thread)
    std::vector<Snapshot> undo_, redo_;
    Snapshot pendingEdit_;
    int editDepth_ = 0;
    PresetRef presetRef_;
    Kit baselineKit_;

    // odd while the message thread changes several values that belong together (kit, state)
    std::atomic<uint32_t> stateSeq_ { 0 };
    juce::String kitName_ { Kit::kInitName }; // message thread
    std::array<juce::String, syd::kNumChannels> channelNames_ {}; // message thread

    static constexpr int kQueueSize = 4096;
    std::array<Event, kQueueSize> queue_ {};
    int queueHead_ = 0, queueTail_ = 0;

    syd::FrameOutput frame_ {};

    // preview: incoming from the message thread, two playing (one may be fading out), finished
    // ones handed back
    std::atomic<PreviewVoice*> previewIncoming_ { nullptr };
    std::array<std::atomic<PreviewVoice*>, 8> previewRetired_ {};
    std::array<PreviewVoice*, 2> previewVoices_ {}; // audio thread
    std::atomic<bool> previewStop_ { false }, previewPlaying_ { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor)
};
