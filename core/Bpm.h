#pragma once

#include "core/detail/InRange.h"
#include <optional>

namespace daw {
class Bpm {
public:
    static std::optional<Bpm> from(double value)
    {
        if (!detail::inRange(value, kMin, kMax)) {
            return std::nullopt;
        }
        return Bpm{value};
    }

    double value() const { return value_; }

private:
    static constexpr double kMin = 20.0;
    static constexpr double kMax = 300.0;

    explicit Bpm(double value) : value_{value} {}

    double value_;
};
}  // namespace daw
