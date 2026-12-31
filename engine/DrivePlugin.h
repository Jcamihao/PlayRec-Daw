#pragma once

#include "core/EqDesign.h"
#include "engine/Conversions.h"

#include <cstddef>
#include <memory>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Overdrive (tanh) ou distortion (cúbica com corte), com oversampling 4x para o harmônico não virar aliasing.
// Latência do oversampling vai para o motor por getLatencySeconds (compensação do Tracktion).
class DrivePlugin : public tracktion::Plugin {
public:
    static constexpr const char* xmlTypeName = "dawDrive";

    explicit DrivePlugin(tracktion::PluginCreationInfo info);
    ~DrivePlugin() override;

    // Tipo: 0 overdrive, 1 distortion. Ajuste sem automação, com undo.
    int type() const { return static_cast<int>(type_.get()); }
    void setType(int value) { type_ = static_cast<float>(value); }

    juce::String getName() const override { return "Overdrive / distortion"; }
    juce::String getPluginType() override { return xmlTypeName; }
    juce::String getSelectableDescription() override { return "Overdrive / distortion"; }
    int getNumOutputChannelsGivenInputs(int numInputChannels) override { return juce::jmin(numInputChannels, 2); }
    double getLatencySeconds() override { return latencySamples_ / sampleRate_; }

    void initialise(const tracktion::PluginInitialisationInfo& info) override;
    void deinitialise() override {}
    void reset() override;
    void applyToBuffer(const tracktion::PluginRenderContext& fc) override;
    void restorePluginStateFromValueTree(const juce::ValueTree& v) override;

private:
    static constexpr int chunk = 512;
    static constexpr int filterStep = 32;

    void processChunk(juce::AudioBuffer<float>& dest, int start, int n, int channels);

    tracktion::ParameterWithStateValue drive_, tone_, level_;  // automatizáveis (dB, Hz, dB)
    juce::CachedValue<float> type_;                           // com undo, sem automação

    std::unique_ptr<juce::dsp::Oversampling<float>> stereo_, mono_;
    juce::AudioBuffer<float> work_{2, chunk};
    BandFilter tone_filter_;
    float preGain_ = 1.0f, outGain_ = 0.5f;
    double toneHz_ = 6000.0;
    double sampleRate_ = 44100.0;
    double latencySamples_ = 0.0;
};
}  // namespace daw
