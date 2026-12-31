#pragma once

#include "core/Effect.h"
#include "engine/Conversions.h"

#include <atomic>
#include <cmath>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Compressor do Tracktion (mesmo som e mesmos parâmetros) que ainda mede entrada, saída e redução por
// bloco para a tela. A thread de áudio só grava atômicos.
class DawCompressorPlugin : public tracktion::CompressorPlugin {
public:
    static constexpr const char* xmlTypeName = "dawCompressor";

    using tracktion::CompressorPlugin::CompressorPlugin;
    ~DawCompressorPlugin() override { notifyListenersOfDeletion(); }

    juce::String getPluginType() override { return xmlTypeName; }

    void applyToBuffer(const tracktion::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr) {
            return;
        }
        const float in = peakDb(fc);
        CompressorPlugin::applyToBuffer(fc);
        const float out = peakDb(fc);
        inDb_.store(in);
        outDb_.store(out);
        reduction_.store(static_cast<float>(gainReductionDb(in, out, outputDb.getCurrentValue())));
        blocks_.fetch_add(1);
    }

    EffectMeter meter() const { return {inDb_.load(), outDb_.load(), reduction_.load(), blocks_.load()}; }

private:
    static float peakDb(const tracktion::PluginRenderContext& fc)
    {
        const int channels = juce::jmin(2, fc.destBuffer->getNumChannels());
        float peak = 0.0f;
        for (int c = 0; c < channels; ++c) {
            peak = juce::jmax(peak, fc.destBuffer->getMagnitude(c, fc.bufferStartSample, fc.bufferNumSamples));
        }
        return juce::Decibels::gainToDecibels(peak, -100.0f);
    }

    std::atomic<float> inDb_{-100.0f}, outDb_{-100.0f}, reduction_{0.0f};
    std::atomic<unsigned> blocks_{0};
};
}  // namespace daw
