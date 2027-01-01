#pragma once

#include "core/PreDelay.h"
#include "engine/Conversions.h"

#include <algorithm>
#include <cmath>
#include <cstring>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Reverb do Tracktion (mesmos parâmetros) sem o atalho dele para silêncio: o original para de
// processar quando um bloco sai quieto, mesmo com eco ainda dentro dos atrasos, e um som de poucos
// milissegundos perde a cauda inteira. Aqui o filtro roda sempre.
// Tem também o pré-atraso (0 a 200 ms) antes do reverb; o som direto não atrasa, por isso ele é somado aqui.
// Sem a propriedade no projeto o pré-atraso é 0 (projetos antigos soam igual); a tela cria o efeito com 20 ms.
class DawReverbPlugin : public tracktion::ReverbPlugin {
public:
    static constexpr const char* xmlTypeName = "dawReverb";

    explicit DawReverbPlugin(tracktion::PluginCreationInfo info) : tracktion::ReverbPlugin(info)
    {
        preDelayParam_ = tracktion::ParameterWithStateValue(*this, "pre-delay", juce::Identifier("reverb_predelay"),
                                                            juce::String::fromUTF8("Pr\xc3\xa9-atraso (ms)"), 0.0f,
                                                            juce::NormalisableRange<float>(0.0f, maxPreDelayMs));
    }
    ~DawReverbPlugin() override { notifyListenersOfDeletion(); }

    juce::String getPluginType() override { return xmlTypeName; }

    void initialise(const tracktion::PluginInitialisationInfo& info) override
    {
        sampleRate_ = info.sampleRate;
        reverb_.setSampleRate(info.sampleRate);
        preDelay_.prepare(info.sampleRate, maxPreDelayMs / 1000.0);
        dryGain_.reset(info.sampleRate, 0.01);  // a mesma rampa do juce::Reverb
        dryGain_.setCurrentAndTargetValue(dryParam->getCurrentValue() * dryScale);
    }

    void reset() override
    {
        reverb_.reset();
        preDelay_.reset();
    }

    void restorePluginStateFromValueTree(const juce::ValueTree& v) override
    {
        tracktion::ReverbPlugin::restorePluginStateFromValueTree(v);
        preDelayParam_.setFromValueTree(v);
    }

    void applyToBuffer(const tracktion::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr) {
            return;
        }
        const juce::ScopedNoDenormals noDenormals;
        juce::Reverb::Parameters params;
        params.roomSize = roomSizeParam->getCurrentValue();
        params.damping = dampParam->getCurrentValue();
        params.wetLevel = wetParam->getCurrentValue();
        params.dryLevel = 0.0f;  // o seco é somado depois, sem passar pelo pré-atraso
        dryGain_.setTargetValue(dryParam->getCurrentValue() * dryScale);
        params.width = widthParam->getCurrentValue();
        params.freezeMode = modeParam->getCurrentValue();
        if (std::memcmp(&params, &reverb_.getParameters(), sizeof(params)) != 0) {
            reverb_.setParameters(params);
        }
        const int total = fc.bufferNumSamples;
        for (int c = 2; c < fc.destBuffer->getNumChannels(); ++c) {
            fc.destBuffer->clear(c, fc.bufferStartSample, total);  // como o original: só estéreo
        }
        const int channels = std::min(2, fc.destBuffer->getNumChannels());
        const int delaySamples = juce::roundToInt(preDelayParam_.getCurrentValue() * 0.001 * sampleRate_);
        for (int done = 0; done < total; done += chunk) {
            const int n = std::min(chunk, total - done);
            float* wet[2] = {};
            for (int c = 0; c < channels; ++c) {
                wet[c] = fc.destBuffer->getWritePointer(c, fc.bufferStartSample + done);
                std::copy_n(wet[c], n, dry_[c]);
                for (int i = 0; i < n; ++i) {
                    if (!std::isfinite(wet[c][i])) {
                        wet[c][i] = 0.0f;  // não entra no anel do pré-atraso nem no reverb
                    }
                }
            }
            preDelay_.process(wet, channels, n, delaySamples);
            if (channels == 2) {
                reverb_.processStereo(wet[0], wet[1], n);
            } else {
                reverb_.processMono(wet[0], n);
            }
            for (int i = 0; i < n; ++i) {
                const float gain = dryGain_.getNextValue();
                for (int c = 0; c < channels; ++c) {
                    wet[c][i] += gain * dry_[c][i];
                }
            }
            // NaN ou infinito ficaria preso nos atrasos para sempre.
            if (n > 0 && (!std::isfinite(wet[0][n - 1]) || (channels == 2 && !std::isfinite(wet[1][n - 1])))) {
                reverb_.reset();
            }
        }
    }

private:
    static constexpr int chunk = 512;
    static constexpr float maxPreDelayMs = 200.0f;
    static constexpr float dryScale = 2.0f;  // dryScaleFactor do juce::Reverb

    juce::Reverb reverb_;
    daw::PreDelay preDelay_;
    tracktion::ParameterWithStateValue preDelayParam_;  // automatizável
    juce::SmoothedValue<float> dryGain_;
    double sampleRate_ = 44100.0;
    float dry_[2][chunk] = {};
};
}  // namespace daw
