#pragma once

#include "core/GainDb.h"
#include "core/LevelInfo.h"
#include "ui/mixer/MixerPaint.h"

namespace daw::ui::mixer {
// Canal master: fixo à direita, sem plugins, pan, M, S nem R (como no mockup).
class MixerMaster : public MixerSurface {
public:
    explicit MixerMaster(Backend& backend);

    void setChannel(ChannelModel master);
    void setLevel(const LevelInfo& level);
    void setTall(bool tall);
    void setEffectBoxHeight(float height);  // tela cheia: a mesma caixa dos canais
    void paint(juce::Graphics& g) override;

protected:
    void onClick(const MixHit& hit) override;
    bool setGain(const MixHit& hit, double db, bool continuing) override;
    bool setPan(const MixHit& hit, double pan, bool continuing) override;
    double defaultGainDb() const override { return kDefaultMasterDb; }

private:
    void paintTall(juce::Graphics& g);  // tela cheia (mockup Canais), em MixerTela.cpp

    ChannelModel master_;
    bool tall_ = false;
    float fxH_ = 146.0f;
};
}  // namespace daw::ui::mixer
