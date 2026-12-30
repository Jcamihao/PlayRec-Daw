#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <optional>
#include <string>
#include <vector>

// Leitor do formato SFZ (só o texto): o subconjunto que o Sampler toca. Opcode desconhecido é ignorado.
// Não há #include nem #define.
namespace daw::sfz {
struct Region {
    std::string sample;  // caminho relativo ao .sfz (já com default_path), com "/"
    int lowKey = 0, highKey = 127, rootKey = 60;
    int lowVelocity = 1, highVelocity = 127;
    double volume = 0.0;  // dB
    double pan = 0.0;     // -100 a 100
    double tune = 0.0;    // semitons (tune em centésimos + transpose)
    long offset = 0;
    std::optional<long> loopStart, loopEnd;  // loop_end inclui o último quadro, como no formato
    std::string loopMode;                    // "", no_loop, one_shot, loop_continuous, loop_sustain
    std::optional<double> attack, decay, sustain, release;  // segundos e %
};

struct Document {
    std::vector<Region> regions;
    std::string error;  // vazio = leu
};

// Nota por número ou nome ("c4" = 60, "f#3", "eb2"); -1 se não for nota.
inline int noteNumber(const std::string& text)
{
    if (text.empty()) {
        return -1;
    }
    std::size_t at = 0;
    int semitone = -1;
    switch (std::tolower(static_cast<unsigned char>(text[0]))) {
        case 'c': semitone = 0; break;
        case 'd': semitone = 2; break;
        case 'e': semitone = 4; break;
        case 'f': semitone = 5; break;
        case 'g': semitone = 7; break;
        case 'a': semitone = 9; break;
        case 'b': semitone = 11; break;
        default: break;
    }
    int octave = 0;
    if (semitone >= 0) {
        at = 1;
        if (at < text.size() && text[at] == '#') {
            ++semitone;
            ++at;
        } else if (at < text.size() && std::tolower(static_cast<unsigned char>(text[at])) == 'b') {
            --semitone;
            ++at;
        }
    }
    char* end = nullptr;
    const long number = std::strtol(text.c_str() + at, &end, 10);
    if (end == text.c_str() + at || *end != '\0') {
        return -1;
    }
    octave = static_cast<int>(number);
    const long note = semitone >= 0 ? (octave + 1L) * 12 + semitone : number;
    return note >= 0 && note <= 127 ? static_cast<int>(note) : -1;
}

namespace detail {
using Opcodes = std::map<std::string, std::string>;

inline double number(const Opcodes& codes, const char* key, double fallback, double low, double high)
{
    const auto found = codes.find(key);
    if (found == codes.end()) {
        return fallback;
    }
    char* end = nullptr;
    const double value = std::strtod(found->second.c_str(), &end);
    return end == found->second.c_str() || !std::isfinite(value) ? fallback : std::clamp(value, low, high);
}

inline std::optional<double> optionalNumber(const Opcodes& codes, const char* key, double low, double high)
{
    return codes.count(key) ? std::optional<double>{number(codes, key, low, low, high)} : std::nullopt;
}

inline int note(const Opcodes& codes, const char* key, int fallback)
{
    const auto found = codes.find(key);
    const int value = found == codes.end() ? -1 : noteNumber(found->second);
    return value < 0 ? fallback : value;
}

inline std::optional<Region> region(const Opcodes& codes, const std::string& defaultPath)
{
    const auto sample = codes.find("sample");
    // regiões de soltura e amostras geradas ("*sine") não tocam aqui
    const auto trigger = codes.find("trigger");
    if (sample == codes.end() || sample->second.empty() || sample->second[0] == '*'
        || (trigger != codes.end() && trigger->second != "attack")) {
        return std::nullopt;
    }
    Region r;
    r.sample = defaultPath + sample->second;
    std::replace(r.sample.begin(), r.sample.end(), '\\', '/');
    const int key = note(codes, "key", -1);
    r.lowKey = note(codes, "lokey", key >= 0 ? key : 0);
    r.highKey = note(codes, "hikey", key >= 0 ? key : 127);
    r.rootKey = note(codes, "pitch_keycenter", key >= 0 ? key : 60);
    r.lowVelocity = static_cast<int>(number(codes, "lovel", 1, 0, 127));
    r.highVelocity = static_cast<int>(number(codes, "hivel", 127, 0, 127));
    r.volume = number(codes, "volume", 0.0, -144.0, 24.0);
    r.pan = number(codes, "pan", 0.0, -100.0, 100.0);
    r.tune = number(codes, "tune", 0.0, -2400.0, 2400.0) / 100.0 + number(codes, "transpose", 0.0, -127.0, 127.0);
    r.offset = static_cast<long>(number(codes, "offset", 0, 0, 1e9));
    if (const auto v = optionalNumber(codes, "loop_start", 0, 1e9)) {
        r.loopStart = static_cast<long>(*v);
    }
    if (const auto v = optionalNumber(codes, "loop_end", 0, 1e9)) {
        r.loopEnd = static_cast<long>(*v);
    }
    if (const auto mode = codes.find("loop_mode"); mode != codes.end()) {
        r.loopMode = mode->second;
    }
    r.attack = optionalNumber(codes, "ampeg_attack", 0.0, 100.0);
    r.decay = optionalNumber(codes, "ampeg_decay", 0.0, 100.0);
    r.sustain = optionalNumber(codes, "ampeg_sustain", 0.0, 100.0);
    r.release = optionalNumber(codes, "ampeg_release", 0.0, 100.0);
    return r;
}
}  // namespace detail

inline Document parse(const std::string& text)
{
    // 1) tira comentários (// até o fim da linha e /* */) e troca as quebras de linha por '\n'
    std::string clean;
    clean.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '/' && i + 1 < text.size() && text[i + 1] == '/' && (i == 0 || std::isspace(static_cast<unsigned char>(text[i - 1])))) {
            while (i < text.size() && text[i] != '\n') {
                ++i;
            }
        } else if (text[i] == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            const auto end = text.find("*/", i + 2);
            i = end == std::string::npos ? text.size() : end + 1;
            continue;
        }
        if (i < text.size()) {
            clean += text[i] == '\r' ? ' ' : text[i];
        }
    }

    Document document;
    detail::Opcodes global, master, group, current, control;
    detail::Opcodes* target = nullptr;
    bool inRegion = false, sawHeader = false;
    std::string defaultPath;
    const auto flush = [&] {
        if (!inRegion) {
            return;
        }
        detail::Opcodes merged = current;
        merged.insert(group.begin(), group.end());  // insert não troca o que a região já tem
        merged.insert(master.begin(), master.end());
        merged.insert(global.begin(), global.end());
        if (auto r = detail::region(merged, defaultPath)) {
            document.regions.push_back(std::move(*r));
        }
        inRegion = false;
    };

    const auto isName = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
    // um opcode começa em "nome=" depois de espaço; o valor vai até o próximo (caminhos têm espaços)
    const auto startsOpcode = [&](std::size_t at) {
        std::size_t end = at;
        while (end < clean.size() && isName(clean[end])) {
            ++end;
        }
        return end > at && end < clean.size() && clean[end] == '=';
    };
    std::size_t i = 0;
    while (i < clean.size()) {
        if (std::isspace(static_cast<unsigned char>(clean[i]))) {
            ++i;
            continue;
        }
        if (clean[i] == '<') {
            const auto end = clean.find('>', i);
            if (end == std::string::npos) {
                break;
            }
            const auto header = clean.substr(i + 1, end - i - 1);
            i = end + 1;
            flush();
            sawHeader = true;
            if (header == "region") {
                current.clear();
                target = &current;
                inRegion = true;
            } else if (header == "group") {
                group.clear();
                target = &group;
            } else if (header == "master") {
                master.clear();
                group.clear();
                target = &master;
            } else if (header == "global") {
                global.clear();
                target = &global;
            } else if (header == "control") {
                target = &control;
            } else {
                target = nullptr;  // <curve>, <effect>...
            }
            continue;
        }
        if (!startsOpcode(i)) {
            while (i < clean.size() && !std::isspace(static_cast<unsigned char>(clean[i]))) {
                ++i;
            }
            continue;
        }
        const auto equals = clean.find('=', i);
        const auto key = clean.substr(i, equals - i);
        std::size_t end = equals + 1;
        while (end < clean.size() && clean[end] != '\n' && clean[end] != '<') {
            if (std::isspace(static_cast<unsigned char>(clean[end]))) {
                std::size_t next = end;
                while (next < clean.size() && (clean[next] == ' ' || clean[next] == '\t')) {
                    ++next;
                }
                if (next >= clean.size() || clean[next] == '\n' || clean[next] == '<' || startsOpcode(next)) {
                    break;
                }
                end = next;
                continue;
            }
            ++end;
        }
        auto value = clean.substr(equals + 1, end - equals - 1);
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) {
            value.pop_back();
        }
        i = end;
        if (target != nullptr) {
            (*target)[key] = value;
            if (target == &control && key == "default_path") {
                defaultPath = value;
            }
        }
    }
    flush();
    if (!sawHeader) {
        document.error = "o arquivo não tem nenhuma seção SFZ";
    } else if (document.regions.empty()) {
        document.error = "o SFZ não tem nenhuma região com amostra";
    }
    return document;
}
}  // namespace daw::sfz
