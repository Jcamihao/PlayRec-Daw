#include "engine/CabinetPlugin.h"

#include "core/IrSpectrum.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace daw {
namespace {
constexpr double maxIrSeconds = 20.0;

struct IrData {
    juce::AudioBuffer<float> buffer;
    double sampleRate = 0.0;
};

// Mensagem de erro, ou vazio quando o arquivo serve.
std::string decodeIr(const juce::File& file, IrData& out)
{
    if (!file.existsAsFile()) {
        return "arquivo do IR não encontrado: " + toUtf8(file.getFullPathName());
    }
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (!reader) {
        return "IR inválido (o arquivo não é um áudio legível): " + toUtf8(file.getFullPathName());
    }
    const int channels = static_cast<int>(reader->numChannels);
    const auto length = reader->lengthInSamples;
    if (channels < 1 || channels > 2) {
        return "IR precisa ser mono ou estéreo";
    }
    if (length <= 0 || !(reader->sampleRate > 0.0)) {
        return "IR vazio ou sem taxa de amostragem";
    }
    if (static_cast<double>(length) > reader->sampleRate * maxIrSeconds) {
        return "IR longo demais (máximo 20 s)";
    }
    out.buffer.setSize(channels, static_cast<int>(length));
    reader->read(&out.buffer, 0, static_cast<int>(length), 0, true, channels == 2);
    float peak = 0.0f;
    for (int ch = 0; ch < channels; ++ch) {
        const float* data = out.buffer.getReadPointer(ch);
        for (int i = 0; i < out.buffer.getNumSamples(); ++i) {
            if (!std::isfinite(data[i])) {
                return "IR com valor inválido (NaN ou infinito)";
            }
            peak = std::max(peak, std::abs(data[i]));
        }
    }
    if (peak == 0.0f) {
        return "IR silencioso (todas as amostras são zero)";
    }
    out.sampleRate = reader->sampleRate;
    return {};
}

// Potência de cada raia da FFT do IR (média dos canais). Devolve a largura da raia em Hz.
double irPower(const IrData& data, std::vector<double>& power)
{
    int order = 11;  // pelo menos 2048 pontos, para o grave ter raias
    while ((1 << order) < data.buffer.getNumSamples()) {
        ++order;
    }
    const int size = 1 << order;
    juce::dsp::FFT fft(order);
    std::vector<float> work(static_cast<std::size_t>(size) * 2);
    power.assign(static_cast<std::size_t>(size / 2) + 1, 0.0);
    const int channels = data.buffer.getNumChannels();
    for (int c = 0; c < channels; ++c) {
        std::fill(work.begin(), work.end(), 0.0f);
        std::copy_n(data.buffer.getReadPointer(c), data.buffer.getNumSamples(), work.begin());
        fft.performFrequencyOnlyForwardTransform(work.data(), true);
        for (std::size_t k = 0; k < power.size(); ++k) {
            power[k] += static_cast<double>(work[k]) * work[k] / channels;
        }
    }
    return data.sampleRate / size;
}

// Chave do console: suavização de um parâmetro em passos, como no EQ de bandas.
float smoothStep(float current, float target, int step, double sampleRate)
{
    const double k = 1.0 - std::exp(-static_cast<double>(step) / (0.02 * sampleRate));
    return static_cast<float>(current + (target - current) * k);
}
void sanitize(float* data, int n)
{
    for (int i = 0; i < n; ++i) {
        if (!std::isfinite(data[i])) {
            data[i] = 0.0f;
        }
    }
}
}  // namespace

Status checkIrFile(const juce::File& file)
{
    IrData data;
    const auto error = decodeIr(file, data);
    if (!error.empty()) {
        return Error{error};
    }
    return success();
}

CabinetPlugin::CabinetPlugin(tracktion::PluginCreationInfo info) : tracktion::Plugin(info)
{
    auto* um = std::addressof(edit.getUndoManager());
    volume_ = tracktion::ParameterWithStateValue(*this, "volume", juce::Identifier("ir_volume"), "Volume (dB)", 0.0f,
                                                 juce::NormalisableRange<float>(-24.0f, 12.0f));
    lowCut_ = tracktion::ParameterWithStateValue(*this, "low-cut", juce::Identifier("ir_lowcut"),
                                                 "Corte de graves (Hz)", 20.0f,
                                                 juce::NormalisableRange<float>(20.0f, 1000.0f, 0.0f, 0.3f));
    highCut_ = tracktion::ParameterWithStateValue(*this, "high-cut", juce::Identifier("ir_highcut"),
                                                  "Corte de agudos (Hz)", 20000.0f,
                                                  juce::NormalisableRange<float>(2000.0f, 20000.0f, 0.0f, 0.3f));
    mixParam_ = tracktion::ParameterWithStateValue(*this, "mix", juce::Identifier("ir_mix"), "Mistura", 1.0f,
                                                   juce::NormalisableRange<float>(0.0f, 1.0f));
    irPath_.referTo(state, juce::Identifier("ir_path"), um, juce::String());
    // Sem a propriedade no estado, um undo do ajuste a apaga e o redo se perde: grava o padrão sem undo.
    if (!state.hasProperty(juce::Identifier("ir_path"))) {
        state.setProperty(juce::Identifier("ir_path"), juce::String(), nullptr);
    }
}

CabinetPlugin::~CabinetPlugin() { notifyListenersOfDeletion(); }

void CabinetPlugin::setIrPath(const juce::String& path)
{
    reload_ = true;
    irPath_ = path;
    syncIr();
}

void CabinetPlugin::syncIr()
{
    // Lê a árvore, não irPath_: num undo o changed() pode chegar antes de o CachedValue se atualizar.
    const auto wanted = state.getProperty(juce::Identifier("ir_path")).toString();
    if (wanted == loadedPath_ && !reload_) {
        return;
    }
    reload_ = false;
    loadedPath_ = wanted;
    error_.clear();

    // Cada IR ganha um Convolution novo, pronto antes de ir para a thread de áudio: prepare() instala o IR
    // na hora. Trocar o IR de um Convolution em uso só vale depois de process() e de uma thread dele.
    std::unique_ptr<juce::dsp::Convolution> next;
    IrData data;
    power_.clear();
    irRate_ = irSeconds_ = 0.0;
    if (wanted.isNotEmpty()) {
        error_ = decodeIr(juce::File(wanted), data);
        if (error_.empty()) {
            irRate_ = data.sampleRate;
            irSeconds_ = data.buffer.getNumSamples() / data.sampleRate;
            binHz_ = irPower(data, power_);
            next = std::make_unique<juce::dsp::Convolution>();
            next->loadImpulseResponse(std::move(data.buffer), data.sampleRate, juce::dsp::Convolution::Stereo::yes,
                                      juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
            next->prepare({sampleRate_, static_cast<juce::uint32>(chunk), 2});
        }
    }
    {
        const juce::SpinLock::ScopedLockType lock(lock_);
        convolution_.swap(next);
    }
    // O Convolution anterior é destruído aqui, fora da thread de áudio.
}

void CabinetPlugin::changed()
{
    syncIr();
    tracktion::Plugin::changed();
}

IrInfo CabinetPlugin::irInfo() const
{
    IrInfo info;
    info.path = toUtf8(irPath_.get());
    info.loaded = convolution_ != nullptr;
    info.error = info.path.empty() ? "nenhum arquivo de IR" : error_;
    info.sampleRate = irRate_;
    info.seconds = irSeconds_;
    return info;
}

std::vector<double> CabinetPlugin::irResponseDb(const std::vector<double>& freqs) const
{
    return power_.empty() ? std::vector<double>{} : irBandDb(power_, binHz_, freqs);
}

void CabinetPlugin::initialise(const tracktion::PluginInitialisationInfo& info)
{
    syncIr();  // projeto recém-aberto
    const juce::SpinLock::ScopedLockType lock(lock_);
    if (sampleRate_ != info.sampleRate) {
        sampleRate_ = info.sampleRate;
        if (convolution_ != nullptr) {
            convolution_->prepare({sampleRate_, static_cast<juce::uint32>(chunk), 2});
        }
    }
    clearState();
}

void CabinetPlugin::reset()
{
    const juce::SpinLock::ScopedLockType lock(lock_);
    clearState();
}

// Zera as caudas e parte dos valores atuais, sem rampa a partir dos padrões.
void CabinetPlugin::clearState()
{
    if (convolution_ != nullptr) {
        convolution_->reset();
    }
    lowFilter_.reset();
    highFilter_.reset();
    lowHz_ = lowCut_.getCurrentValue();
    highHz_ = highCut_.getCurrentValue();
    gain_ = static_cast<float>(std::pow(10.0, volume_.getCurrentValue() / 20.0));
    mix_ = std::clamp(mixParam_.getCurrentValue(), 0.0f, 1.0f);
}

void CabinetPlugin::runConvolution(int n)
{
    const float* in[2] = {dry_.getReadPointer(0), dry_.getReadPointer(1)};
    float* out[2] = {wet_.getWritePointer(0), wet_.getWritePointer(1)};
    juce::dsp::AudioBlock<const float> inBlock(in, 2, static_cast<size_t>(n));
    juce::dsp::AudioBlock<float> outBlock(out, 2, static_cast<size_t>(n));
    juce::dsp::ProcessContextNonReplacing<float> context(inBlock, outBlock);
    convolution_->process(context);
}

void CabinetPlugin::processChunk(juce::AudioBuffer<float>& dest, int start, int n, int channels)
{
    for (int c = 0; c < 2; ++c) {
        dry_.copyFrom(c, 0, dest, channels == 2 ? c : 0, start, n);  // mono vai para os dois canais do IR
        sanitize(dry_.getWritePointer(c), n);    // NaN na entrada envenenaria o IR e os filtros para sempre
    }
    runConvolution(n);

    // Cortes na saída do IR, em passos de 32 amostras para não estalar quando o corte muda.
    float* wet[2] = {wet_.getWritePointer(0), wet_.getWritePointer(1)};
    const double lowTarget = lowCut_.getCurrentValue();
    const double highTarget = highCut_.getCurrentValue();
    for (int done = 0; done < n; done += filterStep) {
        const int step = std::min(filterStep, n - done);
        lowHz_ = smoothStep(static_cast<float>(lowHz_), static_cast<float>(lowTarget), step, sampleRate_);
        highHz_ = smoothStep(static_cast<float>(highHz_), static_cast<float>(highTarget), step, sampleRate_);
        BandSettings low;
        low.enabled = lowHz_ > 20.5;  // no extremo o corte fica desligado, sem colorir o IR
        low.type = BandType::lowCut;
        low.freq = lowHz_;
        low.slopeDb = 12;
        BandSettings high;
        high.enabled = highHz_ < 19999.0;
        high.type = BandType::highCut;
        high.freq = highHz_;
        high.slopeDb = 12;
        lowFilter_.update(low, sampleRate_);
        highFilter_.update(high, sampleRate_);
        float* part[2] = {wet[0] + done, wet[1] + done};
        lowFilter_.process(part, 2, step);
        highFilter_.process(part, 2, step);
    }

    // Volume e mistura por rampa linear dentro do bloco.
    const float gainStart = gain_;
    const float gainEnd = static_cast<float>(std::pow(10.0, volume_.getCurrentValue() / 20.0));
    const float mixStart = mix_;
    const float mixEnd = std::clamp(mixParam_.getCurrentValue(), 0.0f, 1.0f);
    gain_ = gainEnd;
    mix_ = mixEnd;
    for (int i = 0; i < n; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
        const float gain = gainStart + (gainEnd - gainStart) * t;
        const float mix = mixStart + (mixEnd - mixStart) * t;
        for (int c = 0; c < channels; ++c) {
            const float dry = dry_.getSample(c, i);
            const float wetSample = channels == 2 ? wet[c][i] : 0.5f * (wet[0][i] + wet[1][i]);
            float out = (1.0f - mix) * dry + mix * gain * wetSample;
            if (!std::isfinite(out)) {
                out = 0.0f;  // NaN ou infinito não sai para o mix nem para o export
            }
            dest.setSample(c, start + i, out);
        }
    }
}

void CabinetPlugin::applyToBuffer(const tracktion::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0) {
        return;
    }
    const juce::ScopedNoDenormals noDenormals;
    // O lock só fica ocupado durante a troca do IR; aí este bloco passa limpo.
    const juce::SpinLock::ScopedTryLockType lock(lock_);
    if (!lock.isLocked() || convolution_ == nullptr) {
        return;
    }
    const int channels = juce::jlimit(1, 2, fc.destBuffer->getNumChannels());
    for (int done = 0; done < fc.bufferNumSamples; done += chunk) {
        const int n = std::min(chunk, fc.bufferNumSamples - done);
        processChunk(*fc.destBuffer, fc.bufferStartSample + done, n, channels);
    }
}

void CabinetPlugin::restorePluginStateFromValueTree(const juce::ValueTree& v)
{
    volume_.setFromValueTree(v);
    lowCut_.setFromValueTree(v);
    highCut_.setFromValueTree(v);
    mixParam_.setFromValueTree(v);
    if (v.hasProperty(juce::Identifier("ir_path"))) {
        irPath_ = v.getProperty(juce::Identifier("ir_path")).toString();
    }
    syncIr();
}
}  // namespace daw
