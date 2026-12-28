#pragma once

#include "core/detail/InRange.h"
#include <optional>

namespace daw {
class Velocity {
public:
    static std::optional<Velocity> from(int value)
    {
        if (!detail::inRange(value, kMin, kMax)) {
            return std::nullopt;
        }
        return Velocity{value};
    }

    int value() const { return value_; }

private:
    static constexpr int kMin = 1;
    static constexpr int kMax = 127;

    explicit Velocity(int value) : value_{value} {}

    int value_;
};
}  // namespace daw
