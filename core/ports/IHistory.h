#pragma once

#include "core/Result.h"
#include "core/Status.h"

namespace daw {
class IHistory {
public:
    virtual ~IHistory() = default;
    virtual Status undo() = 0;
    virtual Status redo() = 0;
    virtual Result<bool> canUndo() const = 0;
    virtual Result<bool> canRedo() const = 0;
};
}  // namespace daw
