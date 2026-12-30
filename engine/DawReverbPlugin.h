#pragma once

#include "engine/Conversions.h"

#include <cmath>
#include <cstring>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Reverb do Tracktion (mesmos parâmetros) sem o atalho dele para silêncio: o original para de
// processar quando um bloco sai quieto, mesmo com eco ainda dentro dos atrasos, e um som de poucos
// milissegundos perde a cauda inteira. Aqui o filtro roda sempre.
class DawReverbPlugin : public tracktion::ReverbPlugin {
public:
    static constexpr const char* xmlTypeName = "dawReverb";

    using tracktion::ReverbPlugin::ReverbPlugin;
    ~DawReverbPlugin() override { notifyListenersOfDeletion(); }

    juce::String getPluginType() override { return xmlTypeName; }

    void initialise(const tracktion::PluginInitialisationInfo& info) override { reverb_.setSampleRate(info.sampleRate); }
    void reset() override { reverb_.reset(); }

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
        params.dryLevel = dryParam->getCurrentValue();
        params.width = widthParam->getCurrentValue();
        params.freezeMode = modeParam->getCurrentValue();
        if (std::memcmp(&params, &reverb_.getParameters(), sizeof(params)) != 0) {
            reverb_.setParameters(params);
        }
        const int n = fc.bufferNumSamples;
        float* const left = fc.destBuffer->getWritePointer(0, fc.bufferStartSample);
        float* right = nullptr;
        if (fc.destBuffer->getNumChannels() >= 2) {
            for (int c = 2; c < fc.destBuffer->getNumChannels(); ++c) {
                fc.destBuffer->clear(c, fc.bufferStartSample, n);  // como o original: só estéreo
            }
            right = fc.destBuffer->getWritePointer(1, fc.bufferStartSample);
            reverb_.processStereo(left, right, n);
        } else {
            reverb_.processMono(left, n);
        }
        // NaN ou infinito na entrada ficaria preso nos atrasos para sempre.
        if (n > 0 && (!std::isfinite(left[n - 1]) || (right != nullptr && !std::isfinite(right[n - 1])))) {
            reverb_.reset();
        }
    }

private:
    juce::Reverb reverb_;
};
}  // namespace daw
