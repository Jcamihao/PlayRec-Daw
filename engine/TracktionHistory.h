#pragma once

#include "core/ports/IHistory.h"

namespace daw {
class EngineContext;

class TracktionHistory : public IHistory {
public:
    explicit TracktionHistory(EngineContext& context) : context_(context) {}

    Status undo() override;
    Status redo() override;

private:
    EngineContext& context_;
};
}  // namespace daw
