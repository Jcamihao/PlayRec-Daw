#pragma once

#include "core/detail/InRange.h"
#include <optional>

namespace daw {
class Pitch {
public:
    static std::optional<Pitch> from(int value)
    {
        if (!detail::inRange(value, kMin, kMax)) {
            return std::nullopt;
        }
        return Pitch{value};
    }

    int value() const { return value_; }

private:
    static constexpr int kMin = 0;
    static constexpr int kMax = 127;

    explicit Pitch(int value) : value_{value} {}

    int value_;
};
}  // namespace daw
