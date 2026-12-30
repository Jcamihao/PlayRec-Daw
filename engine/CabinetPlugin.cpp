#include "engine/CabinetPlugin.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace daw {
namespace {
constexpr double maxIrSeconds = 20.0;
constexpr double maxIrWaitSeconds = 10.0;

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

// Chave do console: suavização de um parâmetro em passos, como no EQ de bandas.
float smoothStep(float current, float target, int step, double sampleRate)
{
    const double k = 1.0 - std::exp(-static_cast<double>(step) / (0.02 * sampleRate));
    return static_cast<float>(current + (target - current) * k);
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
    irPath_ = path;
    syncIr();
}

void CabinetPlugin::syncIr()
{
    const auto wanted = irPath_.get();
    if (wanted == loadedPath_) {
        return;
    }
    loadedPath_ = wanted;
    hasIr_ = false;
    error_.clear();
    if (wanted.isEmpty()) {
        return;
    }
    IrData data;
    error_ = decodeIr(juce::File(wanted), data);
    if (!error_.empty()) {
        return;
    }
    irRate_ = data.sampleRate;
    irLength_ = data.buffer.getNumSamples();
    // Assíncrono: o IR fica ativo quando o Convolution o instala no próximo processamento.
    convolution_.loadImpulseResponse(std::move(data.buffer), data.sampleRate, juce::dsp::Convolution::Stereo::yes,
                                     juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    hasIr_ = true;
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
    info.loaded = hasIr_ && irActive();
    info.error = error_;
    if (info.path.empty()) {
        info.error = "nenhum arquivo de IR";
    } else if (info.error.empty() && !info.loaded) {
        info.error = "IR ainda carregando";
    }
    return info;
}

int CabinetPlugin::expectedIrSize() const
{
    return static_cast<int>(std::lround(irLength_ * sampleRate_ / irRate_));
}

// O motor instala o IR no processamento; o tamanho aceita pequena diferença de reamostragem.
bool CabinetPlugin::irActive() const
{
    const int size = convolution_.getCurrentIRSize();
    return hasIr_ && size > 0 && std::abs(size - expectedIrSize()) <= 2;
}

void CabinetPlugin::initialise(const tracktion::PluginInitialisationInfo& info)
{
    sampleRate_ = info.sampleRate;
    convolution_.prepare({sampleRate_, static_cast<juce::uint32>(chunk), 2});
    lowFilter_.reset();
    highFilter_.reset();
}

void CabinetPlugin::reset()
{
    convolution_.reset();
    lowFilter_.reset();
    highFilter_.reset();
}

void CabinetPlugin::runConvolution(int n)
{
    const float* in[2] = {dry_.getReadPointer(0), dry_.getReadPointer(1)};
    float* out[2] = {wet_.getWritePointer(0), wet_.getWritePointer(1)};
    juce::dsp::AudioBlock<const float> inBlock(in, 2, static_cast<size_t>(n));
    juce::dsp::AudioBlock<float> outBlock(out, 2, static_cast<size_t>(n));
    juce::dsp::ProcessContextNonReplacing<float> context(inBlock, outBlock);
    convolution_.process(context);
}

// Render offline: o IR entra só no primeiro processamento. Processa silêncio até ele ficar ativo.
void CabinetPlugin::pumpUntilActive()
{
    dry_.clear();
    const auto started = juce::Time::getMillisecondCounterHiRes();
    while (!irActive() && juce::Time::getMillisecondCounterHiRes() - started < maxIrWaitSeconds * 1000.0) {
        runConvolution(chunk);
        juce::Thread::sleep(1);
    }
}

void CabinetPlugin::processChunk(juce::AudioBuffer<float>& dest, int start, int n, int channels)
{
    for (int c = 0; c < 2; ++c) {
        dry_.copyFrom(c, 0, dest, channels == 2 ? c : 0, start, n);  // mono vai para os dois canais do IR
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
        low.type = BandType::lowCut;
        low.freq = lowHz_;
        low.slopeDb = 12;
        BandSettings high;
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
    if (!hasIr_ || !irActive()) {
        if (!fc.isRendering || !hasIr_) {
            return;  // sem IR: passa limpo, sem esperar
        }
        pumpUntilActive();
        if (!irActive()) {
            return;
        }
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
    syncIr();
}
}  // namespace daw
