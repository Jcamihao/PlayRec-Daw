#pragma once

#include "core/Beats.h"
#include "core/Id.h"
#include "core/Pitch.h"
#include "core/Velocity.h"

namespace daw {
struct Note {
    Id id;
    Pitch pitch;
    Beats start;
    Beats length;
    Velocity velocity;
};
}  // namespace daw
