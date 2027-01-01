#pragma once

#include "core/Beats.h"

namespace daw {
struct LoopInfo {
    Beats from;
    Beats to;
    bool enabled;
};
}  // namespace daw
