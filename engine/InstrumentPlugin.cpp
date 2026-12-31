#include "engine/InstrumentPlugin.h"

#include "core/Sfz.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>

namespace daw {
namespace {
const juce::Identifier kindId{"inst_kind"};
const juce::Identifier sfzId{"inst_sfz"};
const juce::Identifier padType{"INSTPAD"};
const juce::Identifier padId{"pad"};
const juce::Identifier fileId{"file"};

constexpr std::uint64_t maxBytes = 1536ull * 1024 * 1024;  // teto das amostras de um instrumento
constexpr double maxSampleSeconds = 600.0;
constexpr int previewVelocity = 100;

juce::Identifier valueId(const juce::String& key) { return juce::Identifier{"inst_" + key}; }
}  // namespace

InstrumentPlugin::InstrumentPlugin(tracktion::PluginCreationInfo info) : tracktion::Plugin(info)
{
    // Sem a propriedade no estado, um undo do ajuste a apaga e o redo se perde: grava o padrão sem undo.
    if (!state.hasProperty(sfzId)) {
        state.setProperty(sfzId, juce::String(), nullptr);
    }
    for (const auto& control : kSfzControls) {
        if (!state.hasProperty(valueId(control.key))) {
            state.setProperty(valueId(control.key), control.def, nullptr);
        }
    }
    readValues();
    loader_ = std::thread([this] { loaderLoop(); });
}

InstrumentPlugin::~InstrumentPlugin()
{
    notifyListenersOfDeletion();
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        quit_ = true;
        ++request_;  // a carga em andamento desiste
    }
    wake_.notify_all();
    loader_.join();
}

InstrumentKind InstrumentPlugin::kind() const
{
    return static_cast<int>(state.getProperty(kindId, 0)) == 1 ? InstrumentKind::sfz : InstrumentKind::drumRack;
}

void InstrumentPlugin::setKind(InstrumentKind kind)
{
    state.setProperty(kindId, kind == InstrumentKind::sfz ? 1 : 0, nullptr);
}

juce::String InstrumentPlugin::getName() const { return kind() == InstrumentKind::sfz ? "Sampler SFZ" : "Drum rack"; }

juce::ValueTree InstrumentPlugin::padTree(int pad) const
{
    for (int i = 0; i < state.getNumChildren(); ++i) {
        const auto child = state.getChild(i);
        if (child.hasType(padType) && static_cast<int>(child[padId]) == pad) {
            return child;
        }
    }
    return {};
}

bool InstrumentPlugin::hasPad(int pad) const { return padTree(pad).isValid(); }

void InstrumentPlugin::setPadSample(int pad, const juce::String& path)
{
    auto* um = getUndoManager();
    if (const auto old = padTree(pad); old.isValid()) {
        state.removeChild(old, um);
    }
    if (path.isNotEmpty()) {
        juce::ValueTree child{padType};
        child.setProperty(padId, pad, nullptr);
        child.setProperty(fileId, path, nullptr);
        for (const auto& control : kPadControls) {
            child.setProperty(control.key, control.def, nullptr);
        }
        state.appendChild(child, um);
    }
    sync();
}

void InstrumentPlugin::setPadValue(int pad, const juce::String& key, double value)
{
    padTree(pad).setProperty(juce::Identifier{key}, value, getUndoManager());
    sync();
}

void InstrumentPlugin::setSfzPath(const juce::String& path)
{
    previousSfz_ = state[sfzId].toString();
    state.setProperty(sfzId, path, getUndoManager());
    requested_.clear();  // o mesmo caminho relê o arquivo (pode ter voltado ao disco)
    sync();
}

void InstrumentPlugin::cancelLoad()
{
    state.setProperty(sfzId, previousSfz_, getUndoManager());
    sync();
}

void InstrumentPlugin::setValue(const juce::String& key, double value)
{
    state.setProperty(valueId(key), value, getUndoManager());
    readValues();
}

void InstrumentPlugin::resetDefaults()
{
    auto* um = getUndoManager();
    if (kind() == InstrumentKind::sfz) {
        for (const auto& control : kSfzControls) {
            state.setProperty(valueId(control.key), control.def, um);
        }
        readValues();
        return;
    }
    for (int pad = 0; pad < kDrumPads; ++pad) {
        if (auto child = padTree(pad); child.isValid()) {
            for (const auto& control : kPadControls) {
                child.setProperty(control.key, control.def, um);
            }
        }
    }
    sync();
}

void InstrumentPlugin::readValues()
{
    for (std::size_t i = 0; i < kSfzControls.size(); ++i) {
        const auto& control = kSfzControls[i];
        const double value = state.getProperty(valueId(control.key), control.def);
        values_[i] = static_cast<float>(juce::jlimit(control.min, control.max, value));
    }
}

InstrumentPlugin::Spec InstrumentPlugin::readSpec() const
{
    Spec spec;
    spec.kind = kind();
    if (spec.kind == InstrumentKind::sfz) {
        spec.sfz = state[sfzId].toString();
        return spec;
    }
    for (int pad = 0; pad < kDrumPads; ++pad) {
        if (const auto child = padTree(pad); child.isValid()) {
            spec.pads[static_cast<std::size_t>(pad)] = {child[fileId].toString(), child["volume"], child["pan"],
                                                        child["tune"], static_cast<double>(child["mute"]) > 0.5};
        }
    }
    return spec;
}

void InstrumentPlugin::sync()
{
    auto spec = readSpec();
    juce::String signature = spec.kind == InstrumentKind::sfz ? "s|" + spec.sfz : juce::String("d");
    for (const auto& pad : spec.pads) {
        signature << "|" << pad.file << ";" << pad.volume << ";" << pad.pan << ";" << pad.tune << ";" << (pad.mute ? 1 : 0);
    }
    if (signature == requested_) {
        return;
    }
    requested_ = signature;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        pending_ = std::move(spec);
        ++request_;
        if (pending_->kind == InstrumentKind::sfz) {
            loaded_.state = pending_->sfz.isEmpty() ? SfzState::empty : SfzState::loading;
            loaded_.progress = 0;
        }
    }
    wake_.notify_all();
}

void InstrumentPlugin::waitLoaded()
{
    sync();
    std::unique_lock<std::mutex> lock(mutex_);
    done_.wait_for(lock, std::chrono::minutes(5), [this] { return !pending_ && !busy_; });
}

void InstrumentPlugin::loaderLoop()
{
    for (;;) {
        Spec spec;
        std::uint64_t request = 0;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return quit_ || pending_.has_value(); });
            if (quit_) {
                return;
            }
            spec = std::move(*pending_);
            pending_.reset();
            request = request_.load();
            busy_ = true;
        }
        try {
            load(spec, request);
        } catch (const std::exception&) {  // falta de memória: o arquivo conta como inválido
            const std::lock_guard<std::mutex> lock(mutex_);
            loaded_.state = SfzState::invalid;
        }
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            busy_ = false;
        }
        done_.notify_all();
    }
}

std::shared_ptr<const sampler::Sample> InstrumentPlugin::decode(const juce::File& file,
                                                                std::optional<std::pair<long, long>>* loop)
{
    if (!file.existsAsFile()) {
        return nullptr;
    }
    const auto key = file.getFullPathName() + "|" + juce::String(file.getLastModificationTime().toMilliseconds());
    if (const auto found = cache_.find(key); found != cache_.end()) {
        if (auto sample = found->second.sample.lock()) {
            if (loop != nullptr) {
                *loop = found->second.loop;
            }
            return sample;
        }
    }
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (!reader || reader->lengthInSamples <= 0 || !(reader->sampleRate > 0.0)
        || static_cast<double>(reader->lengthInSamples) > reader->sampleRate * maxSampleSeconds) {
        return nullptr;
    }
    const int frames = static_cast<int>(reader->lengthInSamples);
    const int channels = reader->numChannels >= 2 ? 2 : 1;
    juce::AudioBuffer<float> buffer(channels, frames);
    if (!reader->read(&buffer, 0, frames, 0, true, channels == 2)) {
        return nullptr;
    }
    auto sample = std::make_shared<sampler::Sample>();
    sample->sampleRate = reader->sampleRate;
    for (int ch = 0; ch < channels; ++ch) {
        auto& data = ch == 0 ? sample->left : sample->right;
        data.assign(buffer.getReadPointer(ch), buffer.getReadPointer(ch) + frames);
        for (auto& value : data) {
            value = std::isfinite(value) ? value : 0.0f;
        }
    }
    Cached cached{sample, std::nullopt};
    // pontos de loop gravados no próprio .wav (chunk "smpl")
    if (reader->metadataValues.getValue("NumSampleLoops", "0").getIntValue() > 0) {
        cached.loop = std::pair<long, long>{static_cast<long>(reader->metadataValues.getValue("Loop0Start", "0").getIntValue()),
                                            static_cast<long>(reader->metadataValues.getValue("Loop0End", "0").getIntValue())};
    }
    if (loop != nullptr) {
        *loop = cached.loop;
    }
    cache_[key] = cached;
    return sample;
}

void InstrumentPlugin::publish(std::unique_ptr<sampler::Instrument> next)
{
    {
        const juce::SpinLock::ScopedLockType lock(audioLock_);
        voices_.retain(*next);
        instrument_.swap(next);
    }
    // o instrumento anterior é destruído aqui, fora da thread de áudio
}

void InstrumentPlugin::load(const Spec& spec, std::uint64_t request)
{
    auto instrument = std::make_unique<sampler::Instrument>();
    Loaded result;
    std::set<const sampler::Sample*> counted;
    const auto count = [&](const std::shared_ptr<const sampler::Sample>& sample) {
        if (counted.insert(sample.get()).second) {
            result.bytes += (sample->left.size() + sample->right.size()) * sizeof(float);
        }
    };

    if (spec.kind == InstrumentKind::drumRack) {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            result.padSamples = loaded_.padSamples;
            result.padRevision = loaded_.padRevision;
        }
        for (std::size_t pad = 0; pad < spec.pads.size(); ++pad) {
            if (superseded(request)) {
                return;
            }
            const auto& settings = spec.pads[pad];
            std::shared_ptr<const sampler::Sample> sample;
            if (settings.file.isNotEmpty()) {
                sample = decode(juce::File(settings.file), nullptr);
                result.padMissing[pad] = sample == nullptr;
            }
            if (sample != result.padSamples[pad]) {
                ++result.padRevision[pad];
                result.padSamples[pad] = sample;
            }
            if (sample == nullptr || settings.mute) {
                continue;
            }
            count(sample);
            sampler::Region region;
            region.sample = sample;
            region.lowKey = region.highKey = region.rootKey = kDrumBaseNote + static_cast<int>(pad);
            region.gain = juce::Decibels::decibelsToGain(static_cast<float>(settings.volume), -100.0f);
            region.pan = static_cast<float>(settings.pan / 50.0);
            region.tune = settings.tune;
            region.oneShot = true;
            instrument->regions.push_back(std::move(region));
        }
    } else if (spec.sfz.isNotEmpty()) {
        const juce::File file(spec.sfz);
        sfz::Document document;
        if (!file.existsAsFile()) {
            result.state = SfzState::missing;
        } else if (file.getSize() > 4 * 1024 * 1024) {
            result.state = SfzState::invalid;
        } else {
            document = sfz::parse(file.loadFileAsString().toStdString());
            result.state = document.error.empty() ? SfzState::ok : SfzState::invalid;
        }
        if (result.state == SfzState::ok) {
            result.zones.fill(KeyZone::outside);
            std::set<juce::String> missing;
            std::array<std::set<int>, 128> layers;
            for (std::size_t i = 0; i < document.regions.size(); ++i) {
                if (superseded(request)) {
                    return;
                }
                {
                    const std::lock_guard<std::mutex> lock(mutex_);
                    loaded_.progress = static_cast<int>(i * 100 / document.regions.size());
                    loaded_.bytes = result.bytes;
                }
                const auto& source = document.regions[i];
                const auto path = file.getParentDirectory().getChildFile(juce::String::fromUTF8(source.sample.c_str()));
                std::optional<std::pair<long, long>> fileLoop;
                const auto sample = decode(path, &fileLoop);
                const int low = std::max(0, source.lowKey), high = std::min(127, source.highKey);
                if (sample == nullptr) {
                    missing.insert(path.getFullPathName());
                    for (int key = low; key <= high; ++key) {
                        auto& zone = result.zones[static_cast<std::size_t>(key)];
                        zone = zone == KeyZone::ok ? zone : KeyZone::missingSample;
                    }
                    continue;
                }
                count(sample);
                if (result.bytes > maxBytes) {
                    result.state = SfzState::invalid;
                    instrument->regions.clear();
                    break;
                }
                sampler::Region region;
                region.sample = sample;
                region.lowKey = source.lowKey;
                region.highKey = source.highKey;
                region.rootKey = source.rootKey;
                region.lowVelocity = source.lowVelocity;
                region.highVelocity = source.highVelocity;
                region.gain = juce::Decibels::decibelsToGain(static_cast<float>(source.volume), -144.0f);
                region.pan = static_cast<float>(source.pan / 100.0);
                region.tune = source.tune;
                region.offset = static_cast<std::size_t>(source.offset);
                region.oneShot = source.loopMode == "one_shot";
                region.loopUntilRelease = source.loopMode == "loop_sustain";
                const bool loops = source.loopMode == "loop_continuous" || source.loopMode == "loop_sustain"
                                   || (source.loopMode.empty() && fileLoop.has_value());
                if (loops) {
                    const long start = source.loopStart.value_or(fileLoop ? fileLoop->first : 0);
                    const long end = source.loopEnd.value_or(fileLoop ? fileLoop->second
                                                                      : static_cast<long>(sample->left.size()) - 1);
                    region.loopStart = static_cast<std::size_t>(std::max(0L, start));
                    region.loopEnd = static_cast<std::size_t>(std::max(0L, end + 1));
                }
                for (int key = low; key <= high; ++key) {
                    result.zones[static_cast<std::size_t>(key)] = KeyZone::ok;
                    layers[static_cast<std::size_t>(key)].insert(source.lowVelocity);
                }
                instrument->regions.push_back(std::move(region));
            }
            for (int key = 0; key < 128; ++key) {
                result.keys += result.zones[static_cast<std::size_t>(key)] == KeyZone::ok ? 1 : 0;
                result.layers = std::max(result.layers, static_cast<int>(layers[static_cast<std::size_t>(key)].size()));
            }
            result.missingSamples = static_cast<int>(missing.size());
            if (result.state == SfzState::ok && instrument->regions.empty()) {
                result.state = SfzState::invalid;  // nenhuma amostra abriu
            } else if (result.state == SfzState::ok && !missing.empty()) {
                result.state = SfzState::partial;
            }
        }
        result.progress = 100;
    }

    if (superseded(request)) {
        return;
    }
    publish(std::move(instrument));
    const std::lock_guard<std::mutex> lock(mutex_);
    if (!superseded(request)) {
        loaded_ = std::move(result);
    }
}

InstrumentInfo InstrumentPlugin::info() const
{
    InstrumentInfo info;
    info.kind = kind();
    const auto path = [](const juce::String& text) {
        const auto utf8 = text.toStdString();
        return std::filesystem::path{std::u8string(utf8.begin(), utf8.end())};
    };
    info.sfz = path(state[sfzId].toString());
    for (std::size_t i = 0; i < kSfzControls.size(); ++i) {
        info.values[i] = state.getProperty(valueId(kSfzControls[i].key), kSfzControls[i].def);
    }
    const auto spec = readSpec();
    const std::lock_guard<std::mutex> lock(mutex_);
    for (std::size_t i = 0; i < info.pads.size(); ++i) {
        const auto& pad = spec.pads[i];
        info.pads[i] = {path(pad.file), pad.volume, pad.pan, pad.tune, pad.mute,
                        pad.file.isNotEmpty() && loaded_.padMissing[i], loaded_.padRevision[i]};
    }
    info.busy = busy_ || pending_.has_value();
    info.state = loaded_.state;
    info.progress = loaded_.progress;
    info.keys = loaded_.keys;
    info.layers = loaded_.layers;
    info.bytes = loaded_.bytes;
    info.missingSamples = loaded_.missingSamples;
    info.zones = loaded_.zones;
    return info;
}

std::vector<float> InstrumentPlugin::padWave(int pad, int points) const
{
    std::shared_ptr<const sampler::Sample> sample;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        sample = loaded_.padSamples[static_cast<std::size_t>(pad)];
    }
    if (sample == nullptr || points <= 0) {
        return {};
    }
    std::vector<float> peaks(static_cast<std::size_t>(points), 0.0f);
    const std::size_t size = sample->left.size();
    for (std::size_t i = 0; i < size; ++i) {
        auto& peak = peaks[i * static_cast<std::size_t>(points) / size];
        peak = std::min(1.0f, std::max(peak, std::abs(sample->left[i])));
    }
    return peaks;
}

void InstrumentPlugin::preview(int note, bool down)
{
    if (note >= 0 && note < 128) {
        (down ? previewOn_ : previewOff_)[static_cast<std::size_t>(note / 64)].fetch_or(std::uint64_t{1} << (note % 64));
    }
}

std::array<bool, 128> InstrumentPlugin::playing() const
{
    std::array<bool, 128> notes{};
    for (std::size_t note = 0; note < notes.size(); ++note) {
        notes[note] = (sounding_[note / 64].load() >> (note % 64)) & 1u;
    }
    return notes;
}

void InstrumentPlugin::initialise(const tracktion::PluginInitialisationInfo& info)
{
    sync();  // projeto recém-aberto
    const juce::SpinLock::ScopedLockType lock(audioLock_);
    sampleRate_ = info.sampleRate;
    voices_.prepare(sampleRate_);
}

void InstrumentPlugin::deinitialise() { reset(); }

void InstrumentPlugin::reset()
{
    const juce::SpinLock::ScopedLockType lock(audioLock_);
    voices_.reset();
    for (auto& word : sounding_) {
        word = 0;
    }
}

void InstrumentPlugin::applyToBuffer(const tracktion::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0) {
        return;
    }
    const juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin(2, fc.destBuffer->getNumChannels());
    for (int c = 0; c < channels; ++c) {
        fc.destBuffer->clear(c, fc.bufferStartSample, fc.bufferNumSamples);
    }
    const juce::SpinLock::ScopedTryLockType lock(audioLock_);
    if (!lock.isLocked() || instrument_ == nullptr || channels < 1) {
        return;
    }
    sampler::Params params;
    params.tune = 0.0;
    if (kind() == InstrumentKind::sfz) {
        params.attack = values_[0].load() / 1000.0;
        params.decay = values_[1].load() / 1000.0;
        params.sustain = values_[2].load() / 100.0;
        params.release = values_[3].load() / 1000.0;
        params.tune = values_[4].load() + values_[5].load() / 100.0;
        params.gain = juce::Decibels::decibelsToGain(values_[6].load(), -100.0f);
    }
    float* left = fc.destBuffer->getWritePointer(0, fc.bufferStartSample);
    float* right = channels > 1 ? fc.destBuffer->getWritePointer(1, fc.bufferStartSample) : nullptr;

    for (std::size_t word = 0; word < 2; ++word) {
        const auto on = previewOn_[word].exchange(0);
        const auto off = previewOff_[word].exchange(0);
        for (int bit = 0; bit < 64 && (on | off) != 0; ++bit) {
            const int note = static_cast<int>(word) * 64 + bit;
            if ((on >> bit) & 1u) {
                voices_.noteOn(*instrument_, note, previewVelocity);
            }
            if ((off >> bit) & 1u) {
                voices_.noteOff(note);
            }
        }
    }

    int done = 0;
    const auto renderTo = [&](int end) {
        if (end > done) {
            voices_.render(params, left + done, right != nullptr ? right + done : nullptr, end - done);
            done = end;
        }
    };
    if (auto* midi = fc.bufferForMidiMessages) {
        if (midi->isAllNotesOff) {
            voices_.allOff();
        }
        for (auto& m : *midi) {
            renderTo(juce::jlimit(done, fc.bufferNumSamples, juce::roundToInt(m.getTimeStamp() * sampleRate_)));
            if (m.isNoteOn()) {
                voices_.noteOn(*instrument_, m.getNoteNumber(), m.getVelocity());
            } else if (m.isNoteOff()) {
                voices_.noteOff(m.getNoteNumber());
            } else if (m.isControllerOfType(64)) {
                voices_.pedal(m.getControllerValue() >= 64);
            } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
                voices_.allOff();
            }
        }
    }
    renderTo(fc.bufferNumSamples);
    const auto mask = voices_.sounding();
    sounding_[0] = mask[0];
    sounding_[1] = mask[1];
}

void InstrumentPlugin::restorePluginStateFromValueTree(const juce::ValueTree& v)
{
    tracktion::copyValueTree(state, v, getUndoManager());
}

void InstrumentPlugin::valueTreeChanged()
{
    readValues();
    sync();
    tracktion::Plugin::valueTreeChanged();
}
}  // namespace daw
