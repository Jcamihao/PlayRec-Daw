#pragma once

#include "core/Status.h"

namespace daw {
class IHistory {
public:
    virtual ~IHistory() = default;
    virtual Status undo() = 0;
    virtual Status redo() = 0;
};
}  // namespace daw
