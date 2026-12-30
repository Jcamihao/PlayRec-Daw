#pragma once

#include "ui/mixer/MixerPaint.h"

namespace daw::ui::mixer {
// Canal master: fixo à direita, sem plugins, pan, M, S nem R (como no mockup).
class MixerMaster : public MixerSurface {
public:
    explicit MixerMaster(Backend& backend);

    void setChannel(ChannelModel master);
    void paint(juce::Graphics& g) override;

protected:
    void onClick(const MixHit& hit) override;
    bool setGain(const MixHit& hit, double db, bool continuing) override;
    bool setPan(const MixHit& hit, double pan, bool continuing) override;

private:
    ChannelModel master_;
};
}  // namespace daw::ui::mixer
