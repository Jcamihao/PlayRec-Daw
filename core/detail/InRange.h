#pragma once


namespace daw::detail {
template <class T>
constexpr bool inRange(T value, T low, T high)
{
    return value >= low && value <= high;
}
}  // namespace daw::detail
