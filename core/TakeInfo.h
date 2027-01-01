#pragma once

#include "core/Beats.h"
#include "core/Id.h"
#include <string>
#include <vector>

namespace daw {
// Trecho em tempos (início e duração) usado no comp.
struct Span {
    Beats start;
    Beats length;
};

struct TakeInfo {
    Id id;
    Id track;
    std::string name;
    Beats start;
    Beats length;
    std::vector<Span> uses;  // trechos do comp que vêm deste take, na ordem da timeline
};
}  // namespace daw
