#pragma once

#include "ui/mixer/MixerPaint.h"

namespace daw::ui::mixer {
// Canais do mixer (faixas e grupos) lado a lado; o Viewport da MixerView rola quando não cabem.
class MixerStrips : public MixerSurface {
public:
    explicit MixerStrips(Backend& backend);

    void setChannels(std::vector<ChannelModel> channels);
    void setGeometry(float stripW, float colW, bool tall);
    void paint(juce::Graphics& g) override;

protected:
    void onClick(const MixHit& hit) override;
    bool setGain(const MixHit& hit, double db, bool continuing) override;
    bool setPan(const MixHit& hit, double pan, bool continuing) override;

private:
    void paintStrip(juce::Graphics& g, juce::Rectangle<float> area, const ChannelModel& channel);

    std::vector<ChannelModel> channels_;
    float stripW_ = kStripMinW;
    float colW_ = kColW;
    bool tall_ = false;
};
}  // namespace daw::ui::mixer
