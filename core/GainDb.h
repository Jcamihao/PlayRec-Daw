#pragma once

#include "core/detail/InRange.h"
#include <optional>

namespace daw {
// Volume do master num projeto novo (padrão do motor): o duplo clique volta a ele.
inline constexpr double kDefaultMasterDb = -3.0;

class GainDb {
public:
    static std::optional<GainDb> from(double value)
    {
        if (!detail::inRange(value, kMin, kMax)) {
            return std::nullopt;
        }
        return GainDb{value};
    }

    double value() const { return value_; }

private:
    static constexpr double kMin = -100.0;
    static constexpr double kMax = 6.0;  // limite do fader do Tracktion

    explicit GainDb(double value) : value_{value} {}

    double value_;
};
}  // namespace daw
