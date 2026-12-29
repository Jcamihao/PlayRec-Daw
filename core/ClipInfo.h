#pragma once

#include "core/Beats.h"
#include "core/Id.h"
#include <optional>
#include <string>

namespace daw {
struct ClipInfo {
    Id id;
    Id track;
    std::string name;
    Beats start;
    Beats length;
    std::optional<int> scene;
};
}  // namespace daw
