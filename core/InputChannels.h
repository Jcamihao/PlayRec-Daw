#pragma once

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <vector>

// Canais de entrada da placa aberta: o que cada faixa de áudio pode escolher (um canal mono ou um par).
// O que se grava no projeto é a chave ("Entrada 2", "Entrada 1+2"), que vale em qualquer driver.
namespace daw {
struct InputChoice {
    int first = 0;  // canal, a partir de 0
    bool stereo = false;
    bool operator==(const InputChoice&) const = default;
};

struct InputChannel {
    std::string key;    // o que ITracks::setInput guarda
    std::string label;  // chave e, entre parênteses, o nome que o driver informa
    InputChoice choice;
    std::string driver;  // o nome que o driver dá ao canal (mono); vazio no par
};

inline std::string inputKey(InputChoice choice)
{
    std::string key = "Entrada " + std::to_string(choice.first + 1);
    if (choice.stereo) {
        key += "+" + std::to_string(choice.first + 2);
    }
    return key;
}

// Um mono por canal e, depois, os pares 1+2, 3+4... names: nomes dos canais ativos, na ordem do driver.
inline std::vector<InputChannel> inputChannelsOf(const std::vector<std::string>& names)
{
    std::vector<InputChannel> out;
    const int count = static_cast<int>(names.size());
    const auto add = [&out](InputChoice choice, const std::string& driver) {
        const auto key = inputKey(choice);
        out.push_back({key, driver.empty() || driver == key ? key : key + " (" + driver + ")", choice,
                       choice.stereo ? std::string{} : driver});
    };
    for (int i = 0; i < count; ++i) {
        add({i, false}, names[static_cast<std::size_t>(i)]);
    }
    for (int i = 0; i + 1 < count; i += 2) {
        const auto& left = names[static_cast<std::size_t>(i)];
        const auto& right = names[static_cast<std::size_t>(i + 1)];
        add({i, true}, left.empty() || right.empty() ? std::string{} : left + " + " + right);
    }
    return out;
}

// Aceita a chave, o rótulo, o nome do driver (só mono) e os nomes "Input 1" / "Input 1 + 2" de projetos
// antigos. Sem diferenciar maiúsculas de minúsculas. nullopt: a placa aberta não tem esse canal.
inline std::optional<InputChoice> parseInput(const std::string& text, const std::vector<std::string>& names)
{
    const auto lower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    };
    const auto wanted = lower(text);
    const auto channels = inputChannelsOf(names);
    for (const auto& channel : channels) {
        const auto first = std::to_string(channel.choice.first + 1);
        const auto old = "input " + first + (channel.choice.stereo ? " + " + std::to_string(channel.choice.first + 2) : "");
        if (wanted == lower(channel.key) || wanted == lower(channel.label) || wanted == old) {
            return channel.choice;
        }
    }
    for (const auto& channel : channels) {
        if (!channel.choice.stereo && wanted == lower(names[static_cast<std::size_t>(channel.choice.first)])) {
            return channel.choice;
        }
    }
    return std::nullopt;
}

// O motor abre um par como estéreo ou como dois monos, nunca os dois ao mesmo tempo.
inline bool inputsClash(InputChoice a, InputChoice b)
{
    return a.first / 2 == b.first / 2 && a.stereo != b.stereo;
}
}  // namespace daw
