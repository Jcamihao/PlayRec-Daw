#pragma once

// Leitura mínima de UMA linha JSON plana (ex.: {"type":"progress","pct":42}) para o protocolo do separador.
// Só lê valores de primeiro nível com chave conhecida; não é um parser JSON completo.
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>

namespace daw {
namespace detail {
inline void appendUtf8(std::string& out, std::uint32_t cp)
{
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

inline std::optional<std::uint32_t> hex4(std::string_view text, std::size_t at)
{
    if (at + 4 > text.size()) {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    for (std::size_t i = at; i < at + 4; ++i) {
        const char c = text[i];
        value <<= 4;
        if (c >= '0' && c <= '9') value |= static_cast<std::uint32_t>(c - '0');
        else if (c >= 'a' && c <= 'f') value |= static_cast<std::uint32_t>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') value |= static_cast<std::uint32_t>(c - 'A' + 10);
        else return std::nullopt;
    }
    return value;
}

// Posição logo depois de "key": ; nullopt se a chave não existe.
inline std::optional<std::size_t> valueStart(std::string_view line, std::string_view key)
{
    const std::string needle = "\"" + std::string{key} + "\"";
    const auto at = line.find(needle);
    if (at == std::string_view::npos) {
        return std::nullopt;
    }
    std::size_t i = at + needle.size();
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i >= line.size() || line[i] != ':') return std::nullopt;
    ++i;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    return i;
}
}  // namespace detail

// Texto de uma chave (com escapes JSON, inclusive \uXXXX e pares substitutos) em UTF-8.
inline std::optional<std::string> jsonString(std::string_view line, std::string_view key)
{
    const auto start = detail::valueStart(line, key);
    if (!start || *start >= line.size() || line[*start] != '\"') {
        return std::nullopt;
    }
    std::string out;
    for (std::size_t i = *start + 1; i < line.size(); ++i) {
        const char c = line[i];
        if (c == '\"') {
            return out;
        }
        if (c != '\\') {
            out += c;
            continue;
        }
        if (++i >= line.size()) break;
        switch (line[i]) {
        case 'n': out += '\n'; break;
        case 't': out += '\t'; break;
        case 'r': out += '\r'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'u': {
            const auto unit = detail::hex4(line, i + 1);
            if (!unit) return std::nullopt;
            i += 4;
            std::uint32_t cp = *unit;
            if (*unit >= 0xD800 && *unit <= 0xDBFF && i + 6 < line.size() && line[i + 1] == '\\' && line[i + 2] == 'u') {
                const auto low = detail::hex4(line, i + 3);
                if (low && *low >= 0xDC00 && *low <= 0xDFFF) {
                    cp = 0x10000 + ((*unit - 0xD800) << 10) + (*low - 0xDC00);
                    i += 6;
                }
            }
            detail::appendUtf8(out, cp);
            break;
        }
        default: out += line[i]; break;  // \" \\ \/
        }
    }
    return std::nullopt;  // aspas não fechadas
}

inline std::optional<double> jsonNumber(std::string_view line, std::string_view key)
{
    const auto start = detail::valueStart(line, key);
    if (!start) {
        return std::nullopt;
    }
    const std::string rest{line.substr(*start, 40)};
    char* end = nullptr;
    const double value = std::strtod(rest.c_str(), &end);
    if (end == rest.c_str()) {
        return std::nullopt;
    }
    return value;
}
}  // namespace daw
