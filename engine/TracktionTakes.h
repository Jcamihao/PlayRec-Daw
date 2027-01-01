#pragma once

#include "core/ports/ITakes.h"

namespace daw {
class EngineContext;

class TracktionTakes : public ITakes {
public:
    explicit TracktionTakes(EngineContext& context) : context_(context) {}

    Result<std::vector<TakeInfo>> list(Id track) const override;
    Status use(Id take, std::optional<Span> span) override;
    Status rename(Id take, const std::string& name) override;
    Status remove(Id take) override;

private:
    EngineContext& context_;
};
}  // namespace daw
