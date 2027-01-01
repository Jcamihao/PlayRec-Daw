#pragma once

#include "core/ports/IGroups.h"

namespace daw {
class EngineContext;

class TracktionGroups : public IGroups {
public:
    explicit TracktionGroups(EngineContext& context) : context_(context) {}

    Result<Id> add(const std::string& name, const std::vector<Id>& tracks) override;
    Status remove(Id group) override;
    Status move(Id track, std::optional<Id> group) override;

private:
    EngineContext& context_;
};
}  // namespace daw
