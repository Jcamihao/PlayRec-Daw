#pragma once

#include "core/FeedbackDelay.h"
#include "engine/Conversions.h"

#include <algorithm>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Delay do Tracktion (mesmos parâmetros e estado) com um passa-baixas na realimentação ("filter", 200 Hz a
// 20 kHz; 20 kHz = desligado). Tipo próprio: projetos antigos, com o "delay" do Tracktion, seguem sem filtro.
class DawDelayPlugin : public tracktion::DelayPlugin {
public:
    static constexpr const char* xmlTypeName = "dawDelay";
    static constexpr int maxLengthMs = 2000;

    explicit DawDelayPlugin(tracktion::PluginCreationInfo info) : tracktion::DelayPlugin(info)
    {
        filterParam_ = tracktion::ParameterWithStateValue(*this, "filter", juce::Identifier("delay_filter"), "Filtro (Hz)",
                                                          20000.0f, juce::NormalisableRange<float>(200.0f, 20000.0f, 0.0f, 0.3f));
    }
    ~DawDelayPlugin() override { notifyListenersOfDeletion(); }

    juce::String getPluginType() override { return xmlTypeName; }

    void initialise(const tracktion::PluginInitialisationInfo& info) override
    {
        // tudo reservado aqui: a thread de áudio não aumenta o anel
        delay_.prepare(info.sampleRate, std::max(maxLengthMs, lengthMs.get()) / 1000.0);
        rate_ = info.sampleRate;
    }
    void deinitialise() override {}
    void reset() override { delay_.reset(); }

    void restorePluginStateFromValueTree(const juce::ValueTree& v) override
    {
        tracktion::DelayPlugin::restorePluginStateFromValueTree(v);
        filterParam_.setFromValueTree(v);
    }

    void applyToBuffer(const tracktion::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0) {
            return;
        }
        const juce::ScopedNoDenormals noDenormals;
        const float db = feedbackDb->getCurrentValue();
        const float feedback = db > getMinDelayFeedbackDb() ? juce::Decibels::decibelsToGain(db) : 0.0f;
        const tracktion::AudioFadeCurve::CrossfadeLevels levels(mixProportion->getCurrentValue());
        for (int c = 2; c < fc.destBuffer->getNumChannels(); ++c) {
            fc.destBuffer->clear(c, fc.bufferStartSample, fc.bufferNumSamples);  // como o original: só estéreo
        }
        const int channels = std::min(2, fc.destBuffer->getNumChannels());
        float* data[2] = {};
        for (int c = 0; c < channels; ++c) {
            data[c] = fc.destBuffer->getWritePointer(c, fc.bufferStartSample);
        }
        delay_.process(data, channels, fc.bufferNumSamples, static_cast<int>(lengthMs.get() * rate_ / 1000.0), feedback,
                       levels.gain2, levels.gain1, filterParam_.getCurrentValue());
    }

private:
    FeedbackDelay delay_;
    tracktion::ParameterWithStateValue filterParam_;  // automatizável
    double rate_ = 44100.0;
};
}  // namespace daw
