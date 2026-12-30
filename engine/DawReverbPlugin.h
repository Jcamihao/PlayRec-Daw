#pragma once

#include "engine/Conversions.h"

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
        if (fc.destBuffer->getNumChannels() >= 2) {
            reverb_.processStereo(left, fc.destBuffer->getWritePointer(1, fc.bufferStartSample), n);
        } else {
            reverb_.processMono(left, n);
        }
    }

private:
    juce::Reverb reverb_;
};
}  // namespace daw
