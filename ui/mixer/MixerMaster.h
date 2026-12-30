#pragma once

#include "ui/mixer/MixerPaint.h"

namespace daw::ui::mixer {
// Canal master: fixo à direita, sem plugins, pan, M, S nem R (como no mockup).
class MixerMaster : public MixerSurface {
public:
    explicit MixerMaster(Backend& backend);

    void setChannel(ChannelModel master);
    void setTall(bool tall);
    void paint(juce::Graphics& g) override;

protected:
    void onClick(const MixHit& hit) override;
    bool setGain(const MixHit& hit, double db, bool continuing) override;
    bool setPan(const MixHit& hit, double pan, bool continuing) override;

private:
    void paintTall(juce::Graphics& g);  // tela cheia (mockup Canais), em MixerTela.cpp

    ChannelModel master_;
    bool tall_ = false;
};
}  // namespace daw::ui::mixer
