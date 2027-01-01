#pragma once

// Regras dos diálogos de timbre, sem JUCE: nome repetido. Testada em tests/timbre_dialog_test.cpp.
#include "core/Timbre.h"
#include "ui/shell/timbres/TimbreList.h"

#include <string_view>
#include <vector>

namespace daw::ui::timbres {
// Timbre que já tem este nome (sem caixa, sem acento, espaços nas pontas ignorados); nullptr se não há.
inline const TimbreInfo* sameName(const std::vector<TimbreInfo>& all, std::string_view name)
{
    const auto key = searchKey(name);
    for (const auto& timbre : all) {
        if (foldName(timbre.name) == key) {
            return &timbre;
        }
    }
    return nullptr;
}
}  // namespace daw::ui::timbres
