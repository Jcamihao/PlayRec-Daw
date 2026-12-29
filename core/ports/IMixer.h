#pragma once

#include "core/GainDb.h"
#include "core/Id.h"
#include "core/Pan.h"
#include "core/Status.h"

namespace daw {
class IMixer {
public:
    virtual ~IMixer() = default;
    virtual Status setGain(Id track, GainDb gain) = 0;
    virtual Status setPan(Id track, Pan pan) = 0;
    virtual Status setMute(Id track, bool muted) = 0;
    virtual Status setSolo(Id track, bool soloed) = 0;
    virtual Status setMasterGain(GainDb gain) = 0;
};
}  // namespace daw
