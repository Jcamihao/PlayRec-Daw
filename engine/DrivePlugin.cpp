#include "engine/DrivePlugin.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace daw {
namespace {
constexpr size_t oversamplingFactor = 2;  // 2^2 = 4x

float overdriveShape(float x) noexcept { return std::tanh(x); }

float distortionShape(float x) noexcept
{
    // Limita a entrada, não a saída: acima de 1 a cúbica volta a descer e dobraria o sinal.
    const float c = juce::jlimit(-1.0f, 1.0f, x);
    return 1.5f * c - 0.5f * c * c * c;
}

std::unique_ptr<juce::dsp::Oversampling<float>> makeOversampling(size_t channels)
{
    return std::make_unique<juce::dsp::Oversampling<float>>(channels, oversamplingFactor,
                                                            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
                                                            false, true);
}

// Atraso de grupo em DC, medido pelo centroide da resposta ao impulso de subir e descer.
// getLatencyInSamples() do JUCE informa 2 amostras a menos neste filtro IIR (medido no export).
double measureLatency()
{
    constexpr int length = 256;
    auto oversampling = makeOversampling(1);
    oversampling->initProcessing(length);
    juce::AudioBuffer<float> impulse(1, length);
    impulse.clear();
    impulse.setSample(0, 0, 1.0f);
    juce::dsp::AudioBlock<float> block(impulse);
    oversampling->processSamplesUp(block);
    oversampling->processSamplesDown(block);
    double sum = 0.0, weighted = 0.0;
    for (int i = 0; i < length; ++i) {
        sum += impulse.getSample(0, i);
        weighted += i * static_cast<double>(impulse.getSample(0, i));
    }
    return std::round(weighted / sum);
}
}  // namespace

DrivePlugin::DrivePlugin(tracktion::PluginCreationInfo info) : tracktion::Plugin(info)
{
    auto* um = std::addressof(edit.getUndoManager());
    drive_ = tracktion::ParameterWithStateValue(*this, "drive", juce::Identifier("od_drive"), "Drive (dB)", 12.0f,
                                                juce::NormalisableRange<float>(0.0f, 40.0f));
    tone_ = tracktion::ParameterWithStateValue(*this, "tone", juce::Identifier("od_tone"), "Tom (Hz)", 6000.0f,
                                               juce::NormalisableRange<float>(500.0f, 16000.0f, 0.0f, 0.3f));
    level_ = tracktion::ParameterWithStateValue(*this, "level", juce::Identifier("od_level"), "Nível de saída (dB)",
                                                -6.0f, juce::NormalisableRange<float>(-30.0f, 6.0f));
    type_.referTo(state, juce::Identifier("od_type"), um, 0.0f);
    // Padrão gravado sem undo: o undo de um ajuste de tipo não pode apagar a propriedade e quebrar o redo.
    if (!state.hasProperty(juce::Identifier("od_type"))) {
        state.setProperty(juce::Identifier("od_type"), 0.0f, nullptr);
    }
    // Latência do oversampling em amostras não depende da taxa: medida uma vez aqui.
    latencySamples_ = measureLatency();
}

DrivePlugin::~DrivePlugin() { notifyListenersOfDeletion(); }

void DrivePlugin::initialise(const tracktion::PluginInitialisationInfo& info)
{
    sampleRate_ = info.sampleRate;
    stereo_ = makeOversampling(2);
    mono_ = makeOversampling(1);
    stereo_->initProcessing(chunk);
    mono_->initProcessing(chunk);
    tone_filter_.reset();
    preGain_ = static_cast<float>(std::pow(10.0, drive_.getCurrentValue() / 20.0));
    outGain_ = static_cast<float>(std::pow(10.0, level_.getCurrentValue() / 20.0));
    toneHz_ = tone_.getCurrentValue();
}

void DrivePlugin::reset()
{
    if (stereo_ != nullptr) {
        stereo_->reset();
    }
    if (mono_ != nullptr) {
        mono_->reset();
    }
    tone_filter_.reset();
}

void DrivePlugin::processChunk(juce::AudioBuffer<float>& dest, int start, int n, int channels)
{
    for (int c = 0; c < channels; ++c) {
        work_.copyFrom(c, 0, dest, c, start, n);
        float* data = work_.getWritePointer(c);
        for (int i = 0; i < n; ++i) {
            if (!std::isfinite(data[i])) {
                data[i] = 0.0f;  // NaN na entrada envenenaria o oversampling e o tom para sempre
            }
        }
    }
    // Pré-ganho por rampa linear dentro do bloco.
    const float preTarget = static_cast<float>(std::pow(10.0, drive_.getCurrentValue() / 20.0));
    for (int c = 0; c < channels; ++c) {
        work_.applyGainRamp(c, 0, n, preGain_, preTarget);
    }
    preGain_ = preTarget;

    const float* in[2] = {work_.getReadPointer(0), channels == 2 ? work_.getReadPointer(1) : nullptr};
    juce::dsp::AudioBlock<const float> inBlock(in, static_cast<size_t>(channels), static_cast<size_t>(n));
    auto& oversampling = channels == 2 ? *stereo_ : *mono_;
    auto up = oversampling.processSamplesUp(inBlock);
    if (type() == 0) {
        juce::dsp::WaveShaper<float, float (*)(float)> shaper{&overdriveShape};
        juce::dsp::ProcessContextReplacing<float> context(up);
        shaper.process(context);
    } else {
        juce::dsp::WaveShaper<float, float (*)(float)> shaper{&distortionShape};
        juce::dsp::ProcessContextReplacing<float> context(up);
        shaper.process(context);
    }
    float* out[2] = {work_.getWritePointer(0), channels == 2 ? work_.getWritePointer(1) : nullptr};
    juce::dsp::AudioBlock<float> outBlock(out, static_cast<size_t>(channels), static_cast<size_t>(n));
    oversampling.processSamplesDown(outBlock);

    // Filtro de tom (passa-baixa) em passos de 32 amostras.
    for (int done = 0; done < n; done += filterStep) {
        const int step = std::min(filterStep, n - done);
        const double k = 1.0 - std::exp(-static_cast<double>(step) / (0.02 * sampleRate_));
        toneHz_ += (tone_.getCurrentValue() - toneHz_) * k;
        BandSettings s;
        s.type = BandType::highCut;
        s.freq = toneHz_;
        s.slopeDb = 12;
        tone_filter_.update(s, sampleRate_);
        float* part[2] = {out[0] + done, out[1] != nullptr ? out[1] + done : nullptr};
        tone_filter_.process(part, channels, step);
    }

    // Nível de saída por rampa linear.
    const float outTarget = static_cast<float>(std::pow(10.0, level_.getCurrentValue() / 20.0));
    for (int c = 0; c < channels; ++c) {
        work_.applyGainRamp(c, 0, n, outGain_, outTarget);
    }
    outGain_ = outTarget;

    for (int c = 0; c < channels; ++c) {
        const float* src = work_.getReadPointer(c);
        float* dst = dest.getWritePointer(c, start);
        for (int i = 0; i < n; ++i) {
            dst[i] = std::isfinite(src[i]) ? src[i] : 0.0f;  // NaN ou infinito não sai
        }
    }
}

void DrivePlugin::applyToBuffer(const tracktion::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0 || stereo_ == nullptr) {
        return;
    }
    const juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jlimit(1, 2, fc.destBuffer->getNumChannels());
    for (int done = 0; done < fc.bufferNumSamples; done += chunk) {
        const int n = std::min(chunk, fc.bufferNumSamples - done);
        processChunk(*fc.destBuffer, fc.bufferStartSample + done, n, channels);
    }
}

void DrivePlugin::restorePluginStateFromValueTree(const juce::ValueTree& v)
{
    drive_.setFromValueTree(v);
    tone_.setFromValueTree(v);
    level_.setFromValueTree(v);
    if (v.hasProperty(juce::Identifier("od_type"))) {
        type_ = static_cast<float>(v.getProperty(juce::Identifier("od_type")));
    }
}
}  // namespace daw
