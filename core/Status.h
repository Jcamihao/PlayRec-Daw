#pragma once

#include "core/Result.h"
#include <variant>

namespace daw {
using Status = Result<std::monostate>;

inline Status success()
{
    return Status{std::monostate{}};
}
}  // namespace daw
