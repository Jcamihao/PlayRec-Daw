#pragma once

#include "core/Result.h"

#include <array>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Regras da atualização do app: versão e manifesto da release. A assinatura é conferida no engine/Updater.
namespace daw::update {
using Version = std::array<unsigned, 3>;

// Só "maior.menor.correção", com números.
inline std::optional<Version> parseVersion(std::string_view text)
{
    Version out{};
    const char* at = text.data();
    const char* const end = at + text.size();
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (i > 0 && (at == end || *at++ != '.')) {
            return std::nullopt;
        }
        const auto [next, error] = std::from_chars(at, end, out[i]);
        if (error != std::errc{} || next == at) {
            return std::nullopt;
        }
        at = next;
    }
    return at == end ? std::optional{out} : std::nullopt;
}

inline bool isNewer(std::string_view candidate, std::string_view current)
{
    const auto a = parseVersion(candidate);
    const auto b = parseVersion(current);
    return a && b && *a > *b;
}

struct Manifest {
    std::string version;
    std::string file;  // nome do Setup, na mesma pasta do manifesto
    std::uint64_t size = 0;
    std::string sha256;  // 64 hexadecimais minúsculos
    std::string notes;
};

inline constexpr std::uint64_t maxSetupBytes = 512ull * 1024 * 1024;

inline Result<Manifest> parseManifest(std::string_view text)
{
    Manifest out;
    bool header = false;
    while (!text.empty()) {
        const auto eol = text.find('\n');
        auto line = text.substr(0, eol);
        text.remove_prefix(eol == std::string_view::npos ? text.size() : eol + 1);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        if (!header) {
            if (line != "playrec-update 1") {
                return Error{"manifesto de atualização desconhecido"};
            }
            header = true;
            continue;
        }
        const auto equals = line.find('=');
        if (equals == std::string_view::npos) {
            continue;
        }
        const auto key = line.substr(0, equals);
        const auto value = line.substr(equals + 1);
        if (key == "version") {
            out.version = value;
        } else if (key == "file") {
            out.file = value;
        } else if (key == "sha256") {
            out.sha256 = value;
        } else if (key == "size") {
            std::from_chars(value.data(), value.data() + value.size(), out.size);
        } else if (key == "notes") {
            out.notes += std::string{value} + '\n';
        }
    }
    const bool plainName = !out.file.empty() && out.file.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") == std::string::npos
        && out.file.front() != '.' && out.file.ends_with(".exe");
    const bool hexHash = out.sha256.size() == 64 && out.sha256.find_first_not_of("0123456789abcdef") == std::string::npos;
    if (!parseVersion(out.version) || !plainName || !hexHash || out.size == 0 || out.size > maxSetupBytes) {
        return Error{"manifesto de atualização inválido"};
    }
    return out;
}
}  // namespace daw::update
