#pragma once

#include "core/ports/IMixer.h"

namespace daw {
class EngineContext;

class TracktionMixer : public IMixer {
public:
    explicit TracktionMixer(EngineContext& context) : context_(context) {}

    Status setGain(Id track, GainDb gain, bool continuing) override;
    Status setPan(Id track, Pan pan, bool continuing) override;
    Status setMute(Id track, bool muted) override;
    Status setSolo(Id track, bool soloed) override;
    Status setMasterGain(GainDb gain, bool continuing) override;
    Result<GainDb> masterGain() const override;

private:
    Status setTrackFlag(Id track, const char* property, bool enabled);

    EngineContext& context_;
};
}  // namespace daw
