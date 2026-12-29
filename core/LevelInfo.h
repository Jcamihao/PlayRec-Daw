#pragma once

#include "core/GainDb.h"
#include "core/Id.h"

namespace daw {
struct LevelInfo {
    Id track;
    GainDb level;  // nível agora; -100 = silêncio
    GainDb peak;   // maior nível desde o último reset
};
}  // namespace daw
