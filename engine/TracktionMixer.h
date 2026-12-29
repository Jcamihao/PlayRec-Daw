#pragma once

#include "core/ports/IMixer.h"

namespace daw {
class EngineContext;

class TracktionMixer : public IMixer {
public:
    explicit TracktionMixer(EngineContext& context) : context_(context) {}

    Status setGain(Id track, GainDb gain) override;
    Status setPan(Id track, Pan pan) override;
    Status setMute(Id track, bool muted) override;
    Status setSolo(Id track, bool soloed) override;
    Status setMasterGain(GainDb gain) override;

private:
    Status setTrackFlag(Id track, const char* property, bool enabled);

    EngineContext& context_;
};
}  // namespace daw
