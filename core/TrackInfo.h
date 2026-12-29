#pragma once

#include "core/GainDb.h"
#include "core/Id.h"
#include "core/Pan.h"
#include "core/TrackKind.h"
#include <string>

namespace daw {
struct TrackInfo {
    Id id;
    std::string name;
    TrackKind kind;
    GainDb gain;
    Pan pan;
    bool mute;
    bool solo;
    bool armed;
};
}  // namespace daw
