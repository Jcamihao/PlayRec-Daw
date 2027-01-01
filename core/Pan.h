#pragma once

#include "core/detail/InRange.h"
#include <optional>

namespace daw {
class Pan {
public:
    static std::optional<Pan> from(double value)
    {
        if (!detail::inRange(value, kMin, kMax)) {
            return std::nullopt;
        }
        return Pan{value};
    }

    double value() const { return value_; }

private:
    static constexpr double kMin = -1.0;
    static constexpr double kMax = 1.0;

    explicit Pan(double value) : value_{value} {}

    double value_;
};
}  // namespace daw
