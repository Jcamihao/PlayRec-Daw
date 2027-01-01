#include "engine/NamAmpPlugin.h"

#include "core/AmpTone.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace daw {
namespace {
std::filesystem::path pathOf(const juce::File& file)
{
    const auto utf8 = file.getFullPathName().toStdString();
    return std::filesystem::path{std::u8string{utf8.begin(), utf8.end()}};
}

float gainOf(float db) { return std::pow(10.0f, db / 20.0f); }
}  // namespace

Status checkNamFile(const juce::File& file)
{
    std::string error;
    if (AmpModel::load(pathOf(file), 48000.0, error) == nullptr) {
        return Error{error};
    }
    return success();
}

NamAmpPlugin::NamAmpPlugin(tracktion::PluginCreationInfo info) : tracktion::Plugin(info)
{
    auto* um = std::addressof(edit.getUndoManager());
    const auto param = [this](const char* id, const char* stateName, const char* name, float def, float low, float high) {
        return tracktion::ParameterWithStateValue(*this, id, juce::Identifier(stateName), juce::String::fromUTF8(name), def,
                                                  juce::NormalisableRange<float>(low, high));
    };
    input_ = param("input", "amp_input", "Ganho de entrada (dB)", 0.0f, -20.0f, 20.0f);
    bass_ = param("bass", "amp_bass", "Grave", 5.0f, 0.0f, 10.0f);
    mid_ = param("mid", "amp_mid", "Médio", 5.0f, 0.0f, 10.0f);
    treble_ = param("treble", "amp_treble", "Agudo", 5.0f, 0.0f, 10.0f);
    gate_ = param("gate", "amp_gate", "Noise gate (dB)", -80.0f, -80.0f, 0.0f);
    output_ = param("output", "amp_output", "Saída (dB)", 0.0f, -40.0f, 12.0f);
    modelPath_.referTo(state, juce::Identifier("nam_path"), um, juce::String());
    // Sem a propriedade no estado, um undo do ajuste a apaga e o redo se perde: grava o padrão sem undo.
    if (!state.hasProperty(juce::Identifier("nam_path"))) {
        state.setProperty(juce::Identifier("nam_path"), juce::String(), nullptr);
    }
}

NamAmpPlugin::~NamAmpPlugin()
{
    loader_.shutdown();  // espera as threads: nenhuma pode chamar o notifier_ depois
    notifier_.cancelPendingUpdate();
    notifyListenersOfDeletion();
}

void NamAmpPlugin::startLoad(const juce::String& path, std::function<void()> commit)
{
    loadError_.clear();
    request_ = {path, state.getProperty(juce::Identifier("nam_path")).toString(), sampleRate_, std::move(commit)};
    notifier_.run = [this] { finishLoad(); };
    loading_ = true;
    loader_.start(
        [file = pathOf(juce::File(path)), rate = sampleRate_](LoadControl& control) {
            Loaded loaded;
            loaded.model = AmpModel::load(file, rate, loaded.error, &control);
            return loaded;
        },
        [notifier = &notifier_] { notifier->triggerAsyncUpdate(); });
}

// Não espera a thread (a tela não trava na leitura de um modelo grande): o resultado dela é descartado.
void NamAmpPlugin::cancelLoad()
{
    loader_.cancel();
    loading_ = false;
}

void NamAmpPlugin::finishLoad()
{
    auto loaded = loader_.take();
    if (!loaded) {
        return;  // aviso de um pedido descartado
    }
    loading_ = false;
    if (loaded->model == nullptr) {
        loadError_ = loaded->error;
        return;
    }
    // O efeito saiu da cadeia, ou o caminho mudou enquanto carregava (desfazer, por exemplo): não sobrescreve.
    if (!state.getParent().isValid() || state.getProperty(juce::Identifier("nam_path")).toString() != request_.previous) {
        return;
    }
    request_.commit();
    loadedPath_ = request_.path;
    loadedRate_ = request_.rate;
    error_.clear();
    std::unique_ptr<AmpModel> next = std::move(loaded->model);
    {
        const juce::SpinLock::ScopedLockType lock(lock_);
        model_.swap(next);
    }
    modelPath_ = request_.path;
    syncModel();  // a taxa pode ter mudado no meio
}

ModelLoad NamAmpPlugin::loadState() const
{
    ModelLoad load;
    load.error = loadError_;
    if (loader_.active()) {
        load.active = true;
        load.percent = loader_.percent();
        load.path = toUtf8(request_.path);
    }
    return load;
}

void NamAmpPlugin::setModelPath(const juce::String& path)
{
    cancelLoad();
    modelPath_ = path;
    syncModel();
}

void NamAmpPlugin::syncModel()
{
    // Lê a árvore, não modelPath_: num undo o changed() pode chegar antes de o CachedValue se atualizar.
    const auto wanted = state.getProperty(juce::Identifier("nam_path")).toString();
    if (wanted == loadedPath_ && sampleRate_ == loadedRate_) {
        return;
    }
    loadedPath_ = wanted;
    loadedRate_ = sampleRate_;
    error_.clear();

    // O modelo novo fica pronto (alocado e aquecido) antes de ir para a thread de áudio.
    std::unique_ptr<AmpModel> next;
    if (wanted.isNotEmpty()) {
        next = AmpModel::load(pathOf(juce::File(wanted)), sampleRate_, error_);
    }
    {
        const juce::SpinLock::ScopedLockType lock(lock_);
        model_.swap(next);
    }
    // O modelo anterior é destruído aqui, fora da thread de áudio.
}

void NamAmpPlugin::changed()
{
    syncModel();
    tracktion::Plugin::changed();
}

IrInfo NamAmpPlugin::modelInfo() const
{
    IrInfo info;
    info.path = toUtf8(state.getProperty(juce::Identifier("nam_path")).toString());
    info.loaded = model_ != nullptr;
    info.error = info.path.empty() ? "nenhum modelo" : error_;
    info.detail = model_ != nullptr ? model_->detail() : std::string{};
    info.brief = model_ != nullptr ? model_->brief() : std::string{};
    return info;
}

EffectMeter NamAmpPlugin::meter() const
{
    EffectMeter meter;
    meter.inDb = inDb_.load();
    meter.outDb = outDb_.load();
    meter.reductionDb = gateDb_.load();
    meter.blocks = blocks_.load();
    return meter;
}

void NamAmpPlugin::initialise(const tracktion::PluginInitialisationInfo& info)
{
    sampleRate_ = info.sampleRate;
    syncModel();  // projeto recém-aberto ou taxa nova
    const juce::SpinLock::ScopedLockType lock(lock_);
    noiseGate_.prepare(sampleRate_);
    clearState();
}

void NamAmpPlugin::reset()
{
    const juce::SpinLock::ScopedLockType lock(lock_);
    clearState();
}

// Zera os estados e parte dos valores atuais, sem rampa a partir dos padrões.
void NamAmpPlugin::clearState()
{
    if (model_ != nullptr) {
        model_->reset();
    }
    noiseGate_.reset();
    for (auto& filter : tone_) {
        filter.reset();
    }
    inGain_ = gainOf(input_.getCurrentValue());
    outGain_ = gainOf(output_.getCurrentValue());
}

void NamAmpPlugin::processChunk(juce::AudioBuffer<float>& dest, int start, int n, int channels, bool bypass)
{
    float* mono = mono_.data();
    const float inEnd = gainOf(input_.getCurrentValue());
    const float inStart = inGain_;
    inGain_ = inEnd;
    float peak = 0.0f;
    for (int i = 0; i < n; ++i) {
        float x = dest.getSample(0, start + i);
        if (channels == 2) {
            x = 0.5f * (x + dest.getSample(1, start + i));
        }
        x = std::isfinite(x) ? x * (inStart + (inEnd - inStart) * (static_cast<float>(i) + 0.5f) / static_cast<float>(n)) : 0.0f;
        peak = std::max(peak, std::abs(x));
        mono[i] = x;
    }
    const auto toDb = [](float value) { return value > 1e-5f ? 20.0f * std::log10(value) : -100.0f; };
    inDb_.store(toDb(peak));
    if (model_ == nullptr || bypass) {
        outDb_.store(toDb(peak));
        gateDb_.store(0.0f);
        blocks_.fetch_add(1);
        return;  // passa limpo: dest não foi tocado
    }

    noiseGate_.process(mono, n, gate_.getCurrentValue());
    float gated = 0.0f;
    for (int i = 0; i < n; ++i) {
        gated = std::max(gated, std::abs(mono[i]));
    }
    outDb_.store(toDb(gated));
    gateDb_.store(20.0f * std::log10(std::max(noiseGate_.gain(), 1e-5f)));
    blocks_.fetch_add(1);
    model_->process(mono, n);
    const auto bands = ampTone(bass_.getCurrentValue(), mid_.getCurrentValue(), treble_.getCurrentValue());
    float* data[1] = {mono};
    for (std::size_t b = 0; b < bands.size(); ++b) {
        tone_[b].update(bands[b], sampleRate_);
        tone_[b].process(data, 1, n);
    }
    const float outEnd = gainOf(output_.getCurrentValue());
    const float outStart = outGain_;
    outGain_ = outEnd;
    for (int i = 0; i < n; ++i) {
        float out = mono[i] * (outStart + (outEnd - outStart) * (static_cast<float>(i) + 0.5f) / static_cast<float>(n));
        if (!std::isfinite(out)) {
            out = 0.0f;
        }
        for (int c = 0; c < channels; ++c) {
            dest.setSample(c, start + i, out);
        }
    }
}

void NamAmpPlugin::applyToBuffer(const tracktion::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0 || fc.destBuffer->getNumChannels() == 0) {
        return;
    }
    const juce::ScopedNoDenormals noDenormals;
    // O lock só fica ocupado durante a troca do modelo; aí este bloco passa limpo.
    const juce::SpinLock::ScopedTryLockType lock(lock_);
    if (!lock.isLocked()) {
        return;
    }
    const int channels = juce::jlimit(1, 2, fc.destBuffer->getNumChannels());
    for (int done = 0; done < fc.bufferNumSamples; done += chunk) {
        const int n = std::min(chunk, fc.bufferNumSamples - done);
        processChunk(*fc.destBuffer, fc.bufferStartSample + done, n, channels, loading_ && !fc.isRendering);
    }
}

void NamAmpPlugin::restorePluginStateFromValueTree(const juce::ValueTree& v)
{
    for (auto* value : {&input_, &bass_, &mid_, &treble_, &gate_, &output_}) {
        value->setFromValueTree(v);
    }
    if (v.hasProperty(juce::Identifier("nam_path"))) {
        modelPath_ = v.getProperty(juce::Identifier("nam_path")).toString();
    }
    syncModel();
}
}  // namespace daw
