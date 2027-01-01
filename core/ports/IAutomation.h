#pragma once

#include "core/Automation.h"
#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"

#include <optional>
#include <vector>

namespace daw {
class IAutomation {
public:
    virtual ~IAutomation() = default;
    // Alvos que a faixa ou grupo pode automatizar: volume, pan e os parâmetros dos plugins externos.
    virtual Result<std::vector<AutomationTargetInfo>> targets(Id track) const = 0;
    // Alvo mostrado na linha de automação da faixa; nullopt = sem automação (linha escondida).
    virtual Status select(Id track, std::optional<AutomationTarget> target) = 0;
    virtual Result<std::optional<AutomationTarget>> selected(Id track) const = 0;
    // Pontos em ordem de tempo; a linha é reta entre eles.
    virtual Result<std::vector<AutomationPoint>> points(Id track, const AutomationTarget& target) const = 0;
    // Devolvem o índice do ponto na ordem de tempo.
    virtual Result<int> add(Id track, const AutomationTarget& target, AutomationPoint point) = 0;
    // continuing = mesmo gesto da chamada anterior (arrasto): não abre outro passo de desfazer.
    virtual Result<int> move(Id track, const AutomationTarget& target, int index, AutomationPoint point,
                             bool continuing = false) = 0;
    virtual Status remove(Id track, const AutomationTarget& target, int index) = 0;
};
}  // namespace daw
