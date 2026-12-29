#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace daw {
// Cor RGB. Só nasce pela fábrica from(), que aceita "#RRGGBB" em maiúsculas ou minúsculas.
class Colour {
public:
    static std::optional<Colour> from(const std::string& text)
    {
        if (text.size() != 7 || text[0] != '#') {
            return std::nullopt;
        }
        const auto red = parseByte(text, 1);
        const auto green = parseByte(text, 3);
        const auto blue = parseByte(text, 5);
        if (!red || !green || !blue) {
            return std::nullopt;
        }
        return Colour{*red, *green, *blue};
    }

    // Sempre em maiúsculas: "#RRGGBB".
    std::string hex() const
    {
        constexpr char digits[] = "0123456789ABCDEF";
        std::string text = "#";
        for (const auto channel : {red_, green_, blue_}) {
            text += digits[channel >> 4];
            text += digits[channel & 0x0F];
        }
        return text;
    }

    bool operator==(const Colour& other) const = default;

private:
    Colour(std::uint8_t red, std::uint8_t green, std::uint8_t blue) : red_{red}, green_{green}, blue_{blue} {}

    static std::optional<int> hexDigit(char digit)
    {
        if (digit >= '0' && digit <= '9') {
            return digit - '0';
        }
        if (digit >= 'a' && digit <= 'f') {
            return digit - 'a' + 10;
        }
        if (digit >= 'A' && digit <= 'F') {
            return digit - 'A' + 10;
        }
        return std::nullopt;
    }

    static std::optional<std::uint8_t> parseByte(const std::string& text, std::size_t offset)
    {
        const auto high = hexDigit(text[offset]);
        const auto low = hexDigit(text[offset + 1]);
        if (!high || !low) {
            return std::nullopt;
        }
        return static_cast<std::uint8_t>(*high * 16 + *low);
    }

    std::uint8_t red_;
    std::uint8_t green_;
    std::uint8_t blue_;
};
}  // namespace daw
