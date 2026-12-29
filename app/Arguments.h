#pragma once

#include "core/Id.h"
#include "core/Status.h"

#include <charconv>
#include <filesystem>
#include <optional>
#include <string>

namespace daw {
inline Status usageError(const std::string& usage)
{
    return Status{Error{"uso: " + usage}};
}

inline std::optional<double> parseNumber(const std::string& text)
{
    double value = 0.0;
    const char* end = text.data() + text.size();
    const auto [last, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || last != end) {
        return std::nullopt;
    }
    return value;
}

inline std::optional<Id> parseId(const std::string& text)
{
    Id id = 0;
    const char* end = text.data() + text.size();
    const auto [last, error] = std::from_chars(text.data(), end, id);
    if (error != std::errc{} || last != end) {
        return std::nullopt;
    }
    return id;
}

inline std::optional<int> parseInteger(const std::string& text)
{
    int value = 0;
    const char* end = text.data() + text.size();
    const auto [last, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || last != end) {
        return std::nullopt;
    }
    return value;
}

inline std::optional<bool> parseSwitch(const std::string& text)
{
    if (text == "on") {
        return true;
    }
    if (text == "off") {
        return false;
    }
    return std::nullopt;
}

inline std::filesystem::path toPath(const std::string& utf8)
{
    return std::filesystem::path{std::u8string(utf8.begin(), utf8.end())};
}
}  // namespace daw
