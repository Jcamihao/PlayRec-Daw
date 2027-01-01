#pragma once

#include "core/Effect.h"
#include "core/NoiseGate.h"
#include "engine/Conversions.h"

#include <algorithm>
#include <atomic>
#include <cmath>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Gate de ruído como efeito da cadeia: limiar, ataque, segura e soltura (core/NoiseGate.h).
class GatePlugin : public tracktion::Plugin {
public:
    static constexpr const char* xmlTypeName = "dawGate";

    explicit GatePlugin(tracktion::PluginCreationInfo info) : tracktion::Plugin(info)
    {
        const auto param = [this](const char* id, const char* stateName, const char* name, float def, float low,
                                  float high) {
            return tracktion::ParameterWithStateValue(*this, id, juce::Identifier(stateName), juce::String::fromUTF8(name),
                                                      def, juce::NormalisableRange<float>(low, high));
        };
        threshold_ = param("threshold", "gate_threshold", "Limiar (dB)", -50.0f, -80.0f, 0.0f);
        attack_ = param("attack", "gate_attack", "Ataque (ms)", 1.0f, 0.1f, 50.0f);
        hold_ = param("hold", "gate_hold", "Segura aberto (ms)", 50.0f, 0.0f, 500.0f);
        release_ = param("release", "gate_release", "Soltura (ms)", 150.0f, 10.0f, 1000.0f);
    }
    ~GatePlugin() override { notifyListenersOfDeletion(); }

    juce::String getName() const override { return "Gate"; }
    juce::String getPluginType() override { return xmlTypeName; }
    juce::String getSelectableDescription() override { return "Gate"; }
    int getNumOutputChannelsGivenInputs(int numInputChannels) override { return juce::jmin(numInputChannels, 2); }

    void initialise(const tracktion::PluginInitialisationInfo& info) override { gate_.prepare(info.sampleRate); }
    void deinitialise() override {}
    void reset() override { gate_.reset(); }

    void restorePluginStateFromValueTree(const juce::ValueTree& v) override
    {
        for (auto* value : {&threshold_, &attack_, &hold_, &release_}) {
            value->setFromValueTree(v);
        }
    }

    void applyToBuffer(const tracktion::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0 || fc.destBuffer->getNumChannels() == 0) {
            return;
        }
        const juce::ScopedNoDenormals noDenormals;
        const int channels = std::min(2, fc.destBuffer->getNumChannels());
        float* data[2] = {};
        for (int c = 0; c < channels; ++c) {
            data[c] = fc.destBuffer->getWritePointer(c, fc.bufferStartSample);
        }
        inDb_.store(peakDb(data, channels, fc.bufferNumSamples));
        gate_.setTimes(attack_.getCurrentValue(), hold_.getCurrentValue(), release_.getCurrentValue());
        gate_.process(data, channels, fc.bufferNumSamples, threshold_.getCurrentValue());
        outDb_.store(peakDb(data, channels, fc.bufferNumSamples));
        gainDb_.store(20.0f * std::log10(std::max(gate_.gain(), 1e-5f)));
        blocks_.fetch_add(1);
    }

    // reductionDb: ganho do gate no fim do bloco (0 aberto, muito negativo fechado).
    EffectMeter meter() const
    {
        EffectMeter meter;
        meter.inDb = inDb_.load();
        meter.outDb = outDb_.load();
        meter.reductionDb = gainDb_.load();
        meter.blocks = blocks_.load();
        return meter;
    }

private:
    static float peakDb(float* const* data, int channels, int n)
    {
        float peak = 0.0f;
        for (int c = 0; c < channels; ++c) {
            for (int i = 0; i < n; ++i) {
                peak = std::max(peak, std::abs(data[c][i]));
            }
        }
        return peak > 1e-5f ? 20.0f * std::log10(peak) : -100.0f;
    }

    tracktion::ParameterWithStateValue threshold_, attack_, hold_, release_;  // automatizáveis
    NoiseGate gate_;                                                          // só a thread de áudio, depois de initialise
    std::atomic<float> inDb_{-100.0f}, outDb_{-100.0f}, gainDb_{0.0f};
    std::atomic<unsigned> blocks_{0};
};
}  // namespace daw
