#include "PluginProcessor.h"

#include "PluginEditor.h"

namespace
{
using syd::host::ParamDef;

juce::String toJuce(std::string_view s) { return juce::String(s.data(), s.size()); }

// Host parameters whose short title (VST3 shortTitle) is the interface label, not a cut-off name.
class IntParam final : public juce::AudioParameterInt
{
public:
    IntParam(const juce::ParameterID& id, const juce::String& fullName, const juce::String& shortName, int max, int def,
             const juce::AudioParameterIntAttributes& attributes)
        : AudioParameterInt(id, fullName, 0, max, def, attributes), label_(shortName)
    {
    }

    juce::String getName(int maximumStringLength) const override
    {
        const auto full = AudioParameterInt::getName(1024);
        return full.length() <= maximumStringLength ? full : label_.substring(0, maximumStringLength);
    }

private:
    juce::String label_;
};

class ChoiceParam final : public juce::AudioParameterChoice
{
public:
    ChoiceParam(const juce::ParameterID& id, const juce::String& fullName, const juce::String& shortName,
                const juce::StringArray& names, int def)
        : AudioParameterChoice(id, fullName, names, def), label_(shortName)
    {
    }

    juce::String getName(int maximumStringLength) const override
    {
        const auto full = AudioParameterChoice::getName(1024);
        return full.length() <= maximumStringLength ? full : label_.substring(0, maximumStringLength);
    }

private:
    juce::String label_;
};

// Globals first, then each channel (parameters.md 5.3). Syd Drums Single leaves out Independent
// Noise, Mute and Solo (decision 17).
template <class Fn>
void forEachHostParam(Fn&& fn)
{
    for (const auto& d : syd::host::globalParams())
        if (!(PluginProcessor::kSingle && d.target == syd::host::kIndependentNoise))
            fn(-1, d);
    for (int ch = 0; ch < PluginProcessor::kChannels; ++ch)
        for (const auto& d : syd::host::channelParams())
            if (!(PluginProcessor::kSingle && (d.target == syd::host::kMute || d.target == syd::host::kSolo)))
                fn(ch, d);
    for (const auto& d : syd::host::masterParams())
        fn(-1, d);
}

int paramInt(const juce::RangedAudioParameter* p) { return juce::roundToInt(p->convertFrom0to1(p->getValue())); }

struct SetupRange
{
    int lo, hi;
};
constexpr SetupRange kSetupRange[] = { { 0, 127 }, { 0, 5 }, { 0, 1 }, { 1, 16 }, { 0, 6 } };

// Preview timing at the engine rate (38,085.9375 Hz).
constexpr int64_t kPreviewSpacing = 6855;     // 180 ms between the channels of a kit preview
constexpr int kPreviewVelocity = 100;
constexpr float kPreviewFadeStep = 1.0f / 256.0f; // a fade-out of about 7 ms
constexpr int32_t kPreviewQuiet = 1 << 15;    // below -96 dBFS counts as silence
constexpr int kPreviewQuietFrames = 9521;     // 0.25 s of silence ends a preview
constexpr int64_t kPreviewMaxTail = 380859;   // and 10 s after its last hit it fades out anyway
} // namespace

// One preview: an engine of its own with the sound or kit, and where it is in its hits.
// Built on the message thread; owned by the audio thread from the moment it takes it.
struct PluginProcessor::PreviewVoice
{
    syd::EngineBridge engine;
    int hits = 1;         // channels 1..hits are played in turn
    int64_t start = -1;   // engine frame of the first hit (audio thread)
    int next = 0;         // next channel to hit
    int quiet = 0;        // frames of silence since the last hit
    int64_t tail = 0;     // frames since the last hit
    int master = -1;      // Master Level applied
    float gain = 1.0f, fade = 0.0f; // fade: gain taken off per frame while fading out
    bool done = false;

    void fadeOut() { fade = kPreviewFadeStep; }

    void render(int64_t frame, float& left, float& right)
    {
        while (next < hits && frame >= start + int64_t(next) * kPreviewSpacing)
            engine.noteOn(next++, kPreviewVelocity);
        syd::FrameOutput out;
        engine.renderFrame(out);
        constexpr float scale = 1.0f / 2147483648.0f;
        left += float(out[0][0]) * scale * gain;
        right += float(out[0][1]) * scale * gain;
        if (fade > 0.0f && (gain -= fade) <= 0.0f)
        {
            gain = 0.0f;
            done = true;
        }
        if (next < hits)
            return;
        const bool silent = std::abs(out[0][0]) < kPreviewQuiet && std::abs(out[0][1]) < kPreviewQuiet && !engine.echoPending();
        quiet = silent ? quiet + 1 : 0;
        if (quiet >= kPreviewQuietFrames)
            done = true;
        if (++tail > kPreviewMaxTail)
            fadeOut();
    }
};

PluginProcessor::PluginProcessor()
    : AudioProcessor(makeBuses()),
      params(*this, nullptr, kSingle ? "SydDrumsSingle" : "SydDrums", createLayout())
{
    resetSetup();
    loadDefaultSetup();
    for (auto& f : appliedSetup_)
        f.fill(-1);
    appliedBus_.fill(-1);

    forEachHostParam([this](int ch, const ParamDef& d)
    {
        HostParam hp;
        hp.param = params.getParameter(paramId(ch, d));
        hp.raw = params.getRawParameterValue(paramId(ch, d));
        hp.ch = ch;
        hp.target = d.target;
        jassert(hp.param != nullptr && hp.raw != nullptr);
        hostParams_.push_back(hp);
        if (ch >= 0 && d.target < int(syd::Param::Count))
            stored_[size_t(ch)][size_t(d.target)] = hp.param;
        if (d.target == syd::host::kEchoTempo)
            echoTempo_ = hp.param;
        for (size_t i = 0; i < masterFxParams_.size(); ++i)
            if (ch < 0 && d.target == syd::host::masterParams()[i].target)
                masterFxParams_[i] = hp.param;
        if (ch >= 0 && d.target == int(syd::Param::NoiseFilterType))
            displayRefs_.raw[size_t(ch)][0] = hp.raw;
        if (ch >= 0 && d.target == int(syd::Param::NoiseAtkMode))
            displayRefs_.raw[size_t(ch)][1] = hp.raw;
        if (ch >= 0 && d.target == int(syd::Param::DistType))
            displayRefs_.raw[size_t(ch)][2] = hp.raw;
    });
    applied_.assign(hostParams_.size(), -1);
    scratch_.assign(hostParams_.size(), 0);

    // Syd Drums Single plays channel 1 only; the other engine channels stay silent.
    if (kSingle)
        for (int ch = 1; ch < syd::kNumChannels; ++ch)
            bridge_.setMute(ch, true);

    processorLayoutsChanged();
}

PluginProcessor::~PluginProcessor()
{
    delete previewIncoming_.exchange(nullptr);
    for (auto*& v : previewVoices_)
    {
        delete v;
        v = nullptr;
    }
    collectPreviews();
}

// Stereo main output plus six optional stereo outputs (decision 17); Syd Drums Single has the
// main output only.
juce::AudioProcessor::BusesProperties PluginProcessor::makeBuses()
{
    auto buses = BusesProperties().withOutput("Main", juce::AudioChannelSet::stereo(), true);
    if (!kSingle)
        for (int b = 1; b < syd::kNumBuses; ++b)
            buses = buses.withOutput("Out " + juce::String(b), juce::AudioChannelSet::stereo(), false);
    return buses;
}

juce::String PluginProcessor::paramId(int ch, const ParamDef& d)
{
    if (ch < 0 || kSingle)
        return toJuce(d.key);
    return "c" + juce::String(ch + 1) + "_" + toJuce(d.key);
}

juce::AudioProcessorValueTreeState::ParameterLayout PluginProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    forEachHostParam([&](int ch, const ParamDef& d)
    {
        const juce::ParameterID id { paramId(ch, d), d.version };
        const juce::String name = (ch >= 0 && !kSingle) ? juce::String(ch + 1) + " " + toJuce(d.name) : toJuce(d.name);
        const juce::String label = toJuce(d.label);
        if (d.list)
        {
            juce::StringArray names;
            for (const auto& s : syd::host::listNames(d.target))
                names.add(s);
            layout.add(std::make_unique<ChoiceParam>(id, name, label, names, d.defaultValue));
            return;
        }
        const int target = d.target, max = d.maxValue;
        auto attributes = juce::AudioParameterIntAttributes()
                              .withStringFromValueFunction([this, target, ch](int v, int)
                              { return juce::String(syd::host::displayText(target, v, displayContext(ch))); })
                              .withValueFromStringFunction([this, target, max, ch](const juce::String& s)
                              { return syd::host::valueFromText(target, max, s.toStdString(), displayContext(ch)); });
        layout.add(std::make_unique<IntParam>(id, name, label, d.maxValue, d.defaultValue, attributes));
    });
    return layout;
}

syd::host::DisplayContext PluginProcessor::displayContext(int ch) const
{
    syd::host::DisplayContext c;
    if (ch < 0 || ch >= syd::kNumChannels)
        return c;
    const auto& r = displayRefs_.raw[size_t(ch)];
    if (r[0] != nullptr)
        c.filterType = juce::roundToInt(r[0]->load());
    if (r[1] != nullptr)
        c.noiseMode = juce::roundToInt(r[1]->load());
    if (r[2] != nullptr)
        c.distType = juce::roundToInt(r[2]->load());
    return c;
}

juce::RangedAudioParameter* PluginProcessor::storedParam(int ch, syd::Param p) const
{
    return stored_[size_t(ch)][size_t(p)];
}

//==============================================================================
bool PluginProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    for (int b = 1; b < layouts.outputBuses.size(); ++b)
    {
        const auto& set = layouts.outputBuses.getReference(b);
        if (!set.isDisabled() && set != juce::AudioChannelSet::stereo())
            return false;
    }
    for (const auto& in : layouts.inputBuses)
        if (!in.isDisabled())
            return false;
    return true;
}

void PluginProcessor::processorLayoutsChanged()
{
    for (int b = 1; b < syd::kNumBuses; ++b)
    {
        const auto* bus = b < kOutputBuses ? getBus(false, b) : nullptr;
        busEnabled_[size_t(b)] = bus != nullptr && bus->isEnabled();
    }
}

void PluginProcessor::prepareToPlay(double sampleRate, int)
{
    resampler_.setup(sampleRate, 2 * kOutputBuses);
    setLatencySamples(resampler_.latency());
    masterFx_.prepare(sampleRate);
    bridge_.reset(); // a fresh engine with the current settings, so renders repeat exactly
    hostPos_ = 0;
    queueHead_ = queueTail_ = 0;
    freshEngine_ = true;
    busHold_.fill(0);
    // the audio thread is stopped here: previews that were playing end now
    for (auto*& v : previewVoices_)
    {
        delete v;
        v = nullptr;
    }
    previewPlaying_ = previewIncoming_.load() != nullptr;
    processorLayoutsChanged();
}

//==============================================================================
void PluginProcessor::syncState()
{
    // The values of one kit load or state restore are taken together or not at all.
    std::array<std::array<int, syd::kNumChannels>, kNumSetupFields> setup {};
    const uint32_t seq = stateSeq_.load();
    if ((seq & 1) == 0)
    {
        for (size_t i = 0; i < hostParams_.size(); ++i)
            scratch_[i] = juce::roundToInt(hostParams_[i].raw->load());
        for (int f = 0; f < kNumSetupFields; ++f)
            for (int ch = 0; ch < kChannels; ++ch)
                setup[size_t(f)][size_t(ch)] = setup_[size_t(f)][size_t(ch)].load();
        const int midiCh = midiChannel_.load();

        if (stateSeq_.load() == seq)
        {
            for (size_t i = 0; i < hostParams_.size(); ++i)
            {
                const int v = scratch_[i];
                if (v == applied_[i])
                    continue;
                applied_[i] = v;
                const auto& hp = hostParams_[i];
                switch (hp.target)
                {
                case syd::host::kMute: bridge_.setMute(hp.ch, v != 0); break;
                case syd::host::kSolo: bridge_.setSolo(hp.ch, v != 0); break;
                case syd::host::kMasterLevel: bridge_.setMasterLevel(v); break;
                case syd::host::kIndependentNoise: bridge_.setIndependentNoise(v != 0); break;
                case syd::host::kEchoSync: bridge_.setEchoSync(v != 0); break;
                case syd::host::kEchoTempo: bridge_.setEchoTempo(v); break;
                case syd::host::kEchoDivision: bridge_.setEchoDivision(v); break;
                case syd::host::kMasterCompressor: masterSettings_.compressor = float(v) / 100.0f; break;
                case syd::host::kMasterDrive: masterSettings_.drive = float(v) / 100.0f; break;
                case syd::host::kMasterCrunch: masterSettings_.crunch = float(v) / 100.0f; break;
                case syd::host::kMasterTransients: masterSettings_.transients = float(v - 100) / 100.0f; break;
                default: bridge_.setParam(hp.ch, syd::Param(hp.target), v); break;
                }
            }

            for (int ch = 0; ch < kChannels; ++ch)
            {
                auto changed = [&](SetupField f)
                {
                    const int v = setup[size_t(f)][size_t(ch)];
                    if (v == appliedSetup_[size_t(f)][size_t(ch)])
                        return false;
                    appliedSetup_[size_t(f)][size_t(ch)] = v;
                    return true;
                };
                if (changed(kMidiNote))
                    bridge_.setMidiNote(ch, setup[kMidiNote][size_t(ch)]);
                if (changed(kVelocityCurve))
                    bridge_.setVelocityCurve(ch, setup[kVelocityCurve][size_t(ch)]);
                if (changed(kChromatic))
                    bridge_.setChromatic(ch, setup[kChromatic][size_t(ch)] != 0);
                if (changed(kChromaticChannel))
                    bridge_.setChromaticChannel(ch, setup[kChromaticChannel][size_t(ch)]);
                if (changed(kOutput) && !kSingle)
                    bridge_.setOutput(ch, setup[kOutput][size_t(ch)]);
            }
            if (!kSingle && midiCh != appliedMidiChannel_)
                bridge_.setMidiChannel(appliedMidiChannel_ = midiCh);
        }
    }

    for (int b = 1; b < syd::kNumBuses; ++b)
    {
        const int on = busEnabled_[size_t(b)].load() ? 1 : 0;
        if (on != appliedBus_[size_t(b)])
            bridge_.setBusEnabled(b, (appliedBus_[size_t(b)] = on) != 0);
    }
}

void PluginProcessor::queueEvent(const Event& e)
{
    const int next = (queueTail_ + 1) % kQueueSize;
    if (next == queueHead_)
        return; // full: drop
    queue_[size_t(queueTail_)] = e;
    queueTail_ = next;
}

void PluginProcessor::renderFrame()
{
    const int64_t f = resampler_.framesPushed();
    while (queueHead_ != queueTail_ && queue_[size_t(queueHead_)].frame <= f)
    {
        const auto& e = queue_[size_t(queueHead_)];
        if (e.ch >= 0)
            bridge_.noteOn(e.ch, e.velocity);
        else
            bridge_.noteOnNote(e.note, e.velocity, e.midiChannel);
        queueHead_ = (queueHead_ + 1) % kQueueSize;
    }

    bridge_.renderFrame(frame_, taps_);
    // the preview, added after the meters and before the resampler; nothing at all without one
    float previewL = 0.0f, previewR = 0.0f;
    const bool preview = previewVoices_[0] != nullptr || previewVoices_[1] != nullptr;
    if (preview)
        for (auto* p : previewVoices_)
            if (p != nullptr && !p->done)
                p->render(f, previewL, previewR);
    for (int ch = 0; ch < kChannels; ++ch)
        chPeakRun_[size_t(ch)] = std::max(chPeakRun_[size_t(ch)], std::abs(int64_t(taps_.eq[size_t(ch)])));
    for (int b = 0; b < kOutputBuses; ++b)
        for (int c = 0; c < 2; ++c)
        {
            const int64_t a = std::abs(int64_t(frame_[size_t(b)][size_t(c)]));
            if (b == 0)
                mainPeakRun_ = std::max(mainPeakRun_, a);
            if (a >= 2145336164) // 0.999 of full scale
                clipRun_ = true;
        }
    constexpr float scale = 1.0f / 2147483648.0f; // full scale = 2^31
    std::array<float, syd::Resampler::kMaxChannels> v {};
    for (int b = 0; b < kOutputBuses; ++b)
    {
        v[size_t(2 * b)] = float(frame_[size_t(b)][0]) * scale;
        v[size_t(2 * b + 1)] = float(frame_[size_t(b)][1]) * scale;
    }
    if (preview)
    {
        v[0] += previewL;
        v[1] += previewR;
    }
    resampler_.push(v.data());
}

void PluginProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    // Engine time up to the first sample of this block, with the settings of the previous block.
    const int64_t blockFrame = resampler_.frameForHostSample(hostPos_);
    while (resampler_.framesPushed() < blockFrame)
        renderFrame();

    // This block's settings take effect at that frame, before any note of the block.
    syncState();
    if (freshEngine_)
    {
        // The first block after prepareToPlay brings the kit (a state restored or a kit loaded
        // before playback). Nothing sounds yet, so its waves are selected at once instead of
        // after the fade of a wave change (tone-common.md 2.1): the plugin then starts exactly
        // as syd-render renders the same kit.
        bridge_.finishWaveSwitches();
        freshEngine_ = (stateSeq_.load() & 1) != 0; // a kit load in progress: try again next block
    }
    double bpm = 120.0;
    bool tempoValid = false;
    if (auto* ph = getPlayHead())
        if (const auto position = ph->getPosition())
            if (const auto hostBpm = position->getBpm(); hostBpm.hasValue() && *hostBpm > 0.0)
            {
                bpm = *hostBpm;
                tempoValid = true;
            }
    bridge_.setHostTempo(bpm, tempoValid);
    previewBlock(blockFrame, bpm, tempoValid);

    // Auditions from the editor start with the block.
    for (int ch = 0; ch < kChannels; ++ch)
        if (auditions_[size_t(ch)].exchange(0) > 0)
            queueEvent({ blockFrame, ch, 0, 80, 0 });

    // Note-ons start at the engine frame of their position (voice.md 4). Note-offs are ignored.
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (!msg.isNoteOn())
            continue;
        const int pos = juce::jlimit(0, juce::jmax(0, n - 1), meta.samplePosition);
        Event e { resampler_.frameForHostSample(hostPos_ + pos), -1, msg.getNoteNumber(), msg.getVelocity(), msg.getChannel() };
        if (kSingle)
        {
            // every note plays channel 1; with Chromatic on the note also sets the pitch
            if (setup(kChromatic, 0) != 0)
                e.midiChannel = setup(kChromaticChannel, 0);
            else
                e.ch = 0;
        }
        else if (const int ch = learnChannel_.exchange(-1); ch >= 0)
        {
            setSetup(kMidiNote, ch, e.note);
            bridge_.setMidiNote(ch, e.note);
            appliedSetup_[kMidiNote][size_t(ch)] = e.note;
        }
        queueEvent(e);
    }

    // An output that no channel is routed to carries only zeros: the resampler skips it (the
    // buffer is already cleared). It keeps running for one resampler window after the last
    // channel leaves it, so the end of that channel's sound comes out complete.
    std::array<bool, syd::kNumBuses> active {};
    active[0] = true;
    for (int b = 1; b < kOutputBuses; ++b)
    {
        bool used = false;
        for (int ch = 0; ch < kChannels; ++ch)
            used = used || appliedSetup_[kOutput][size_t(ch)] == b;
        active[size_t(b)] = used || busHold_[size_t(b)] > 0;
        busHold_[size_t(b)] = used ? 2 * resampler_.latency() + 4 : std::max(0, busHold_[size_t(b)] - n);
    }

    std::array<float*, syd::Resampler::kMaxChannels> out {};
    uint32_t mask = 0;
    for (int b = 0; b < kOutputBuses; ++b)
    {
        const auto* bus = getBus(false, b);
        if (bus == nullptr || !bus->isEnabled() || !active[size_t(b)])
            continue;
        auto bb = getBusBuffer(buffer, false, b);
        if (bb.getNumChannels() < 2)
            continue;
        out[size_t(2 * b)] = bb.getWritePointer(0);
        out[size_t(2 * b + 1)] = bb.getWritePointer(1);
        mask |= 3u << (2 * b);
    }

    std::array<float, syd::Resampler::kMaxChannels> s {};
    for (int i = 0; i < n; ++i)
    {
        while (resampler_.framesPushed() < resampler_.framesNeeded())
            renderFrame();
        resampler_.pull(s.data(), mask);
        for (size_t c = 0; c < size_t(2 * kOutputBuses); ++c)
            if (out[c] != nullptr)
                out[c][i] = s[c];
    }
    hostPos_ += n;

    // The master effects on the main output (decision 23). Off, they leave it untouched; on, the
    // main meter and the clip light read their output.
    masterFx_.set(masterSettings_);
    if (masterFx_.active() && out[0] != nullptr && out[1] != nullptr)
    {
        masterFx_.process(out[0], out[1], n);
        float pk = 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
                pk = std::max(pk, std::abs(out[size_t(c)][i]));
        mainPeakRun_ = int64_t(std::min(pk, 1.0f) * 2147483648.0f);
        if (pk >= 0.999f)
            clipRun_ = true;
    }

    for (int ch = 0; ch < syd::kNumChannels; ++ch)
        hits_[size_t(ch)] = bridge_.hitCount(ch);

    // publish the meters: the editor takes the peak and resets it
    constexpr float fullScale = 1.0f / 2147483648.0f;
    for (int ch = 0; ch < kChannels; ++ch)
    {
        const float v = float(chPeakRun_[size_t(ch)]) * fullScale;
        float old = chPeak_[size_t(ch)].load();
        while (v > old && !chPeak_[size_t(ch)].compare_exchange_weak(old, v)) {}
        chPeakRun_[size_t(ch)] = 0;
    }
    {
        const float v = float(mainPeakRun_) * fullScale;
        float old = mainPeak_.load();
        while (v > old && !mainPeak_.compare_exchange_weak(old, v)) {}
        mainPeakRun_ = 0;
    }
    if (clipRun_)
        clip_ = true;
    clipRun_ = false;
}

void PluginProcessor::previewBlock(int64_t blockFrame, double bpm, bool tempoValid)
{
    if (previewStop_.exchange(false))
        for (auto* v : previewVoices_)
            if (v != nullptr)
                v->fadeOut();
    // A new preview starts at this block's first frame; what plays fades out. With both slots
    // taken (a fade still running) it waits a block.
    const int free = previewVoices_[0] == nullptr ? 0 : previewVoices_[1] == nullptr ? 1 : -1;
    if (free >= 0)
        if (auto* v = previewIncoming_.exchange(nullptr))
        {
            for (auto* o : previewVoices_)
                if (o != nullptr)
                    o->fadeOut();
            v->start = blockFrame;
            previewVoices_[size_t(free)] = v;
        }
    const int master = juce::jlimit(0, 127, globalValue(syd::host::kMasterLevel));
    bool playing = previewIncoming_.load() != nullptr;
    for (auto*& v : previewVoices_)
    {
        if (v == nullptr)
            continue;
        if (v->done)
        {
            // hand it back to the message thread to be freed; if every slot is full it waits
            for (auto& r : previewRetired_)
                if (r.load() == nullptr)
                {
                    r.store(v);
                    v = nullptr;
                    break;
                }
            continue;
        }
        if (v->master != master)
            v->engine.setMasterLevel(v->master = master);
        v->engine.setHostTempo(bpm, tempoValid);
        playing = true;
    }
    previewPlaying_ = playing;
}

int PluginProcessor::globalValue(int target) const
{
    for (const auto& hp : hostParams_)
        if (hp.ch < 0 && hp.target == target)
            return juce::roundToInt(hp.raw->load());
    return 0;
}

PluginProcessor::PreviewVoice* PluginProcessor::makePreview(int hits) const
{
    auto* v = new PreviewVoice();
    v->hits = hits;
    auto& e = v->engine;
    v->master = juce::jlimit(0, 127, globalValue(syd::host::kMasterLevel));
    e.setMasterLevel(v->master);
    if (!kSingle)
        e.setIndependentNoise(globalValue(syd::host::kIndependentNoise) != 0);
    e.setEchoSync(globalValue(syd::host::kEchoSync) != 0);
    e.setEchoDivision(globalValue(syd::host::kEchoDivision));
    e.setEchoTempo(globalValue(syd::host::kEchoTempo));
    return v;
}

void PluginProcessor::publishPreview(PreviewVoice* v)
{
    v->engine.finishWaveSwitches(); // nothing sounds yet: the waves are selected at once
    collectPreviews();
    delete previewIncoming_.exchange(v); // one the audio thread never took
    previewPlaying_ = true;
}

void PluginProcessor::previewSound(const syd::ChannelParams& sound, int velocityCurve)
{
    auto* v = makePreview(1);
    for (const auto& info : syd::paramTable())
        if (info.id != syd::Param::EchoBpm)
            v->engine.setParam(0, info.id, sound[info.id]);
    v->engine.setVelocityCurve(0, velocityCurve);
    publishPreview(v);
}

void PluginProcessor::previewKit(const Kit& kit)
{
    auto* v = makePreview(kChannels);
    for (int ch = 0; ch < kChannels; ++ch)
    {
        for (const auto& info : syd::paramTable())
            if (info.id != syd::Param::EchoBpm)
                v->engine.setParam(ch, info.id, kit.channels[size_t(ch)][info.id]);
        v->engine.setVelocityCurve(ch, kit.velocityCurve[size_t(ch)]);
    }
    v->engine.setEchoTempo(kit.echoTempo);
    publishPreview(v);
}

void PluginProcessor::stopPreview()
{
    delete previewIncoming_.exchange(nullptr);
    previewStop_ = true;
    collectPreviews();
}

void PluginProcessor::collectPreviews()
{
    for (auto& r : previewRetired_)
        delete r.exchange(nullptr);
}

void PluginProcessor::audition(int ch)
{
    if (ch >= 0 && ch < kChannels)
        ++auditions_[size_t(ch)];
}

float PluginProcessor::takeChannelPeak(int ch)
{
    return ch >= 0 && ch < kChannels ? chPeak_[size_t(ch)].exchange(0.0f) : 0.0f;
}

float PluginProcessor::takeMainPeak() { return mainPeak_.exchange(0.0f); }

bool PluginProcessor::takeClip() { return clip_.exchange(false); }

//==============================================================================
PluginProcessor::Snapshot PluginProcessor::snapshot() const
{
    Snapshot s;
    s.values.reserve(hostParams_.size());
    for (const auto& hp : hostParams_)
        s.values.push_back(paramInt(hp.param));
    for (int ch = 0; ch < syd::kNumChannels; ++ch)
        s.velocityCurve[size_t(ch)] = setup(kVelocityCurve, ch);
    s.kitName = kitName_;
    s.channelNames = channelNames_;
    s.presetRef = presetRef_;
    return s;
}

void PluginProcessor::restore(const Snapshot& s)
{
    if (s.values.size() != hostParams_.size())
        return;
    beginStateChange();
    for (size_t i = 0; i < hostParams_.size(); ++i)
        setParamValue(hostParams_[i].param, s.values[i]);
    for (int ch = 0; ch < kChannels; ++ch)
        setSetup(kVelocityCurve, ch, s.velocityCurve[size_t(ch)]);
    kitName_ = s.kitName;
    channelNames_ = s.channelNames;
    presetRef_ = s.presetRef;
    endStateChange();
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void PluginProcessor::beginEdit()
{
    if (editDepth_++ == 0)
        pendingEdit_ = snapshot();
}

void PluginProcessor::endEdit()
{
    if (editDepth_ == 0 || --editDepth_ > 0)
        return;
    if (snapshot() == pendingEdit_)
        return;
    undo_.push_back(std::move(pendingEdit_));
    if (undo_.size() > 200)
        undo_.erase(undo_.begin());
    redo_.clear();
}

void PluginProcessor::undo()
{
    if (undo_.empty() || editDepth_ > 0)
        return;
    redo_.push_back(snapshot());
    const auto s = undo_.back();
    undo_.pop_back();
    restore(s);
}

void PluginProcessor::redo()
{
    if (redo_.empty() || editDepth_ > 0)
        return;
    undo_.push_back(snapshot());
    const auto s = redo_.back();
    redo_.pop_back();
    restore(s);
}

//==============================================================================
int PluginProcessor::setup(SetupField f, int ch) const
{
    return setup_[size_t(f)][size_t(juce::jlimit(0, syd::kNumChannels - 1, ch))].load();
}

void PluginProcessor::setSetup(SetupField f, int ch, int value)
{
    if (ch < 0 || ch >= syd::kNumChannels)
        return;
    setup_[size_t(f)][size_t(ch)] = juce::jlimit(kSetupRange[f].lo, kSetupRange[f].hi, value);
}

void PluginProcessor::setMidiChannel(int ch) { midiChannel_ = juce::jlimit(0, 16, ch); }

void PluginProcessor::resetSetup()
{
    for (int ch = 0; ch < syd::kNumChannels; ++ch)
    {
        setup_[kMidiNote][size_t(ch)] = 36 + ch;
        setup_[kVelocityCurve][size_t(ch)] = 0;
        setup_[kChromatic][size_t(ch)] = 0;
        setup_[kChromaticChannel][size_t(ch)] = ch + 1;
        setup_[kOutput][size_t(ch)] = 0;
    }
    midiChannel_ = 0;
}

void PluginProcessor::routeChannels(bool ownOutputs)
{
    if (kSingle)
        return;
    for (int ch = 0; ch < kChannels; ++ch)
        setSetup(kOutput, ch, ownOutputs ? ch + 1 : 0);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

juce::File PluginProcessor::defaultSetupFile() { return UserBank::file().getSiblingFile("Default Setup.json"); }

bool PluginProcessor::hasDefaultSetup() { return !kSingle && defaultSetupFile().existsAsFile(); }

void PluginProcessor::clearDefaultSetup() { defaultSetupFile().deleteFile(); }

// { "format", "version", "midi_channel", "channels": [ { "midi_note", "chromatic",
//   "chromatic_channel", "output" } x6 ] }; velocity curves belong to the kit, not here
void PluginProcessor::saveSetupAsDefault() const
{
    if (kSingle)
        return;
    juce::Array<juce::var> chans;
    for (int ch = 0; ch < kChannels; ++ch)
    {
        auto* c = new juce::DynamicObject();
        c->setProperty("midi_note", setup(kMidiNote, ch));
        c->setProperty("chromatic", setup(kChromatic, ch));
        c->setProperty("chromatic_channel", setup(kChromaticChannel, ch));
        c->setProperty("output", setup(kOutput, ch));
        chans.add(juce::var(c));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty("format", "Syd Drums default setup");
    root->setProperty("version", 1);
    root->setProperty("midi_channel", midiChannel());
    root->setProperty("channels", chans);
    const auto f = defaultSetupFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(juce::JSON::toString(juce::var(root)));
}

void PluginProcessor::loadDefaultSetup()
{
    if (kSingle || !defaultSetupFile().existsAsFile())
        return;
    const auto json = juce::JSON::parse(defaultSetupFile());
    const auto* chans = json["channels"].getArray();
    if (chans == nullptr)
        return;
    setMidiChannel(json.getProperty("midi_channel", 0));
    for (int ch = 0; ch < juce::jmin(kChannels, chans->size()); ++ch)
    {
        const auto& c = (*chans)[ch];
        setSetup(kMidiNote, ch, c.getProperty("midi_note", 36 + ch));
        setSetup(kChromatic, ch, c.getProperty("chromatic", 0));
        setSetup(kChromaticChannel, ch, c.getProperty("chromatic_channel", ch + 1));
        setSetup(kOutput, ch, c.getProperty("output", 0));
    }
}

void PluginProcessor::setParamValue(juce::RangedAudioParameter* p, int value)
{
    if (p != nullptr && paramInt(p) != value)
        p->setValueNotifyingHost(p->convertTo0to1(float(value)));
}

void PluginProcessor::setMasterFx(const Kit::MasterFx& fx)
{
    for (size_t i = 0; i < masterFxParams_.size(); ++i)
        setParamValue(masterFxParams_[i], fx[i]);
}

void PluginProcessor::setKeepMasterFx(bool on)
{
    if (on == keepMasterFx_)
        return;
    keepMasterFx_ = on;
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void PluginProcessor::loadKit(const Kit& kit)
{
    beginStateChange();
    if (!keepMasterFx_)
        setMasterFx(kit.masterFx);
    for (int ch = 0; ch < kChannels; ++ch)
    {
        for (const auto& info : syd::paramTable())
            if (info.id != syd::Param::EchoBpm)
                setParamValue(storedParam(ch, info.id), kit.channels[size_t(ch)][info.id]);
        setSetup(kVelocityCurve, ch, kit.velocityCurve[size_t(ch)]);
    }
    setParamValue(echoTempo_, kit.echoTempo);
    kitName_ = kit.name;
    channelNames_ = {};
    for (int ch = 0; ch < kChannels; ++ch)
        channelNames_[size_t(ch)] = Kit::cleanChannelName(kit.channelNames[size_t(ch)]);
    endStateChange();
    baselineKit_ = currentKit();
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void PluginProcessor::loadChannel(int ch, const syd::ChannelParams& sound, int velocityCurve, bool asPreset,
                                  std::optional<juce::String> name, std::optional<Kit::MasterFx> masterFx)
{
    if (ch < 0 || ch >= kChannels)
        return;
    beginStateChange();
    if (kSingle && masterFx.has_value() && !keepMasterFx_)
        setMasterFx(*masterFx);
    for (const auto& info : syd::paramTable())
        if (info.id != syd::Param::EchoBpm)
            setParamValue(storedParam(ch, info.id), sound[info.id]);
    setSetup(kVelocityCurve, ch, velocityCurve);
    if (name.has_value())
        channelNames_[size_t(ch)] = Kit::cleanChannelName(*name);
    endStateChange();
    if (kSingle && asPreset)
        baselineKit_ = currentKit(); // in Syd Drums Single a channel preset is the preset
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

Kit PluginProcessor::currentKit() const
{
    Kit kit;
    kit.name = kitName_;
    for (int ch = 0; ch < kChannels; ++ch)
    {
        for (const auto& info : syd::paramTable())
            if (info.id != syd::Param::EchoBpm)
                kit.channels[size_t(ch)][info.id] = paramInt(storedParam(ch, info.id));
        kit.velocityCurve[size_t(ch)] = setup(kVelocityCurve, ch);
        kit.channelNames[size_t(ch)] = channelNames_[size_t(ch)];
    }
    kit.echoTempo = paramInt(echoTempo_);
    for (size_t i = 0; i < masterFxParams_.size(); ++i)
        kit.masterFx[i] = paramInt(masterFxParams_[i]);
    return kit;
}

juce::String PluginProcessor::kitName() const { return kitName_; }

void PluginProcessor::markRandomKit()
{
    kitName_ = kRandomKitName;
    presetRef_.random = true;
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

juce::String PluginProcessor::channelName(int ch) const
{
    return ch >= 0 && ch < kChannels ? channelNames_[size_t(ch)] : juce::String();
}

void PluginProcessor::setChannelName(int ch, const juce::String& name)
{
    if (ch < 0 || ch >= kChannels)
        return;
    const auto n = Kit::cleanChannelName(name);
    if (n == channelNames_[size_t(ch)])
        return;
    channelNames_[size_t(ch)] = n;
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void PluginProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = params.copyState();
    state.setProperty("stateVersion", 1, nullptr);
    state.setProperty("kitName", kitName_, nullptr);
    if (presetRef_.bank >= 0)
    {
        state.setProperty("presetBank", presetRef_.bank, nullptr);
        state.setProperty("presetIndex", presetRef_.index, nullptr);
    }
    if (presetRef_.random)
        state.setProperty("presetRandom", 1, nullptr);

    juce::ValueTree setupTree("SETUP");
    setupTree.setProperty("midiChannel", midiChannel_.load(), nullptr);
    setupTree.setProperty("keepMasterFx", keepMasterFx_ ? 1 : 0, nullptr);
    for (int ch = 0; ch < kChannels; ++ch)
    {
        juce::ValueTree c("CHANNEL");
        c.setProperty("index", ch + 1, nullptr);
        c.setProperty("midiNote", setup(kMidiNote, ch), nullptr);
        c.setProperty("velocityCurve", setup(kVelocityCurve, ch), nullptr);
        c.setProperty("chromatic", setup(kChromatic, ch), nullptr);
        c.setProperty("chromaticChannel", setup(kChromaticChannel, ch), nullptr);
        if (!kSingle)
            c.setProperty("output", setup(kOutput, ch), nullptr);
        if (channelNames_[size_t(ch)].isNotEmpty())
            c.setProperty("name", channelNames_[size_t(ch)], nullptr);
        setupTree.appendChild(c, nullptr);
    }
    state.appendChild(setupTree, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void PluginProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(params.state.getType()))
        return;
    auto tree = juce::ValueTree::fromXml(*xml);
    const auto setupTree = tree.getChildWithName("SETUP");
    tree.removeChild(setupTree, nullptr);
    const auto name = tree.getProperty("kitName", Kit::kInitName).toString();
    tree.removeProperty("kitName", nullptr);
    tree.removeProperty("stateVersion", nullptr);
    const PresetRef ref { int(tree.getProperty("presetBank", -1)), int(tree.getProperty("presetIndex", -1)),
                          int(tree.getProperty("presetRandom", 0)) != 0 };
    tree.removeProperty("presetBank", nullptr);
    tree.removeProperty("presetIndex", nullptr);
    tree.removeProperty("presetRandom", nullptr);

    beginStateChange();
    params.replaceState(tree);
    // the state's own setup, never the default setup: what a state leaves out is as in 0.10
    resetSetup();
    channelNames_ = {}; // a state without names (older versions) has empty ones
    // A restored state never loads master effects from a kit: they are host parameters of the
    // state itself. A state from before 0.11.0 keeps them on kit loads, as it did.
    keepMasterFx_ = !setupTree.isValid() || int(setupTree.getProperty("keepMasterFx", 1)) != 0;
    if (setupTree.isValid())
    {
        setMidiChannel(setupTree.getProperty("midiChannel", 0));
        for (const auto& c : setupTree)
        {
            const int ch = int(c.getProperty("index", 0)) - 1;
            if (ch < 0 || ch >= kChannels)
                continue;
            setSetup(kMidiNote, ch, c.getProperty("midiNote", 36 + ch));
            setSetup(kVelocityCurve, ch, c.getProperty("velocityCurve", 0));
            setSetup(kChromatic, ch, c.getProperty("chromatic", 0));
            setSetup(kChromaticChannel, ch, c.getProperty("chromaticChannel", ch + 1));
            setSetup(kOutput, ch, c.getProperty("output", 0));
            channelNames_[size_t(ch)] = Kit::cleanChannelName(c.getProperty("name", "").toString());
        }
    }
    kitName_ = name;
    endStateChange();
    presetRef_ = ref;
    baselineKit_ = currentKit();
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PluginProcessor(); }
