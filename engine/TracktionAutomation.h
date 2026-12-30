#pragma once

#include "core/ports/IAutomation.h"

namespace daw {
class EngineContext;

// Curvas de automação do Tracktion (AutomationCurve) dos controles de faixa e dos plugins externos.
class TracktionAutomation : public IAutomation {
public:
    explicit TracktionAutomation(EngineContext& context) : context_(context) {}

    Result<std::vector<AutomationTargetInfo>> targets(Id track) const override;
    Status select(Id track, std::optional<AutomationTarget> target) override;
    Result<std::optional<AutomationTarget>> selected(Id track) const override;
    Result<std::vector<AutomationPoint>> points(Id track, const AutomationTarget& target) const override;
    Result<int> add(Id track, const AutomationTarget& target, AutomationPoint point) override;
    Result<int> move(Id track, const AutomationTarget& target, int index, AutomationPoint point,
                     bool continuing) override;
    Status remove(Id track, const AutomationTarget& target, int index) override;

private:
    EngineContext& context_;
};
}  // namespace daw
