#pragma once

#include "core/Beats.h"
#include "core/Id.h"

#include <string>

namespace daw {
// Alvo de automação: volume ou pan do controle da faixa (ou do grupo), ou um parâmetro de plugin externo.
struct AutomationTarget {
    enum class Kind { volume, pan, plugin };

    Kind kind = Kind::volume;
    Id plugin = 0;       // só em Kind::plugin: id do plugin
    std::string param;   // só em Kind::plugin: paramID do parâmetro do plugin

    bool operator==(const AutomationTarget&) const = default;
};

struct AutomationTargetInfo {
    AutomationTarget target;
    std::string name;  // "Volume", "Pan" ou "Plugin: Parâmetro"
};

// value é a fração do intervalo do parâmetro, de 0 a 1 (0 = mínimo, 1 = máximo).
struct AutomationPoint {
    Beats at;
    double value = 0.0;
};
}  // namespace daw
