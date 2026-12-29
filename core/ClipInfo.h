#pragma once

#include "core/Beats.h"
#include "core/Colour.h"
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
    std::optional<Colour> colour;  // só a cor própria do clipe; nullopt = padrão
    std::optional<Id> take;        // take de origem, quando o clipe veio de um take
};
}  // namespace daw
