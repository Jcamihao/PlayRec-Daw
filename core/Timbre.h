#pragma once

// Timbre: a cadeia inteira de uma faixa (efeitos, instrumento, ordem, ligado, ajustes e arquivos) salva com nome.
// Aqui só tipos e regras puras; o formato em arquivo está em engine/TracktionTimbres.cpp.
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace daw {
// Grupos do navegador, na ordem em que aparecem.
inline constexpr std::array<const char*, 4> kTimbreGroups{"Violão", "Guitarra", "Piano", "Outros"};
inline constexpr std::size_t kMaxTimbreName = 60;  // em bytes UTF-8

struct TimbrePlugin {
    std::string name;
    std::string kind;  // nome de effectKindName, "vst", "sampler", "drum" ou "sfz"
    bool enabled = true;
    bool instrument = false;
    bool missing = false;     // plugin não instalado: o lugar fica guardado e o som passa direto
    std::string missingFile;  // modelo .nam, IR ou sample que não está mais no disco (vazio = tudo certo)
};

struct TimbreInfo {
    std::string id;
    std::string name;
    std::string group;
    bool favorite = false;
    bool instrument = false;  // tem instrumento: só entra em faixa MIDI
    std::vector<TimbrePlugin> plugins;
};

// Situação de uma faixa: a cadeia atual e o timbre dela (id vazio = sem timbre).
struct TrackTimbre {
    std::string id;
    std::string name;
    bool modified = false;
    std::vector<TimbrePlugin> chain;
};

// O que aplicar um timbre numa faixa faria.
struct TimbrePreview {
    std::string blocked;  // vazio = pode aplicar
    bool confirm = false;  // algo se perderia: perguntar antes
    std::vector<TimbrePlugin> leaving;
    std::vector<TimbrePlugin> entering;
};

inline bool anyMissing(const std::vector<TimbrePlugin>& plugins)
{
    for (const auto& plugin : plugins) {
        if (plugin.missing || !plugin.missingFile.empty()) {
            return true;
        }
    }
    return false;
}

// Minúsculas e sem acento (ASCII e Latin-1 em UTF-8): busca e nome repetido.
inline std::string foldName(std::string_view text)
{
    // Segundo byte de U+00C0..U+00FF depois de 0xC3; '.' = fica como está.
    static constexpr char latin[] = "aaaaaa.ceeeeiiii.nooooo..uuuuy..aaaaaa.ceeeeiiii.nooooo..uuuuy.y";
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c >= 'A' && c <= 'Z') {
            out += static_cast<char>(c - 'A' + 'a');
        } else if (c == 0xC3 && i + 1 < text.size()) {
            const int next = static_cast<unsigned char>(text[i + 1]) - 0x80;
            if (next >= 0 && next < 64 && latin[next] != '.') {
                out += latin[next];
            } else {
                out += text[i];
                out += text[i + 1];
            }
            ++i;
        } else {
            out += text[i];
        }
    }
    return out;
}

// Nome sem espaços nas pontas; nullopt se vazio, longo demais ou com caractere de controle.
inline std::optional<std::string> cleanTimbreName(std::string_view name)
{
    while (!name.empty() && name.front() == ' ') name.remove_prefix(1);
    while (!name.empty() && name.back() == ' ') name.remove_suffix(1);
    if (name.empty() || name.size() > kMaxTimbreName) {
        return std::nullopt;
    }
    for (const char c : name) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) {
            return std::nullopt;
        }
    }
    return std::string{name};
}

// Id é o nome do arquivo: 32 hexadecimais, nunca um caminho.
inline bool validTimbreId(std::string_view id)
{
    return id.size() == 32 && id.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

inline bool validTimbreGroup(std::string_view group)
{
    for (const char* known : kTimbreGroups) {
        if (group == known) {
            return true;
        }
    }
    return false;
}

// Grupo sugerido ao salvar, pelo nome da faixa.
inline std::string timbreGroupFor(std::string_view trackName)
{
    const auto name = foldName(trackName);
    const auto has = [&name](const char* part) { return name.find(part) != std::string::npos; };
    if (has("violao")) return kTimbreGroups[0];
    if (has("guitarra")) return kTimbreGroups[1];
    if (has("piano") || has("teclado")) return kTimbreGroups[2];
    return kTimbreGroups[3];
}

// Regra de aplicar: faixa MIDI mantém o instrumento quando o timbre não tem um, e só pergunta
// quando algo se perderia (cadeia sem timbre, ou timbre com alterações).
inline TimbrePreview planTimbre(bool midiTrack, const TrackTimbre& track, const TimbreInfo& timbre)
{
    TimbrePreview plan;
    plan.entering = timbre.plugins;
    if (timbre.instrument && !midiTrack) {
        plan.blocked = "o timbre tem instrumento: só entra em faixa MIDI";
    }
    for (const auto& plugin : track.chain) {
        if (timbre.instrument || !plugin.instrument) {
            plan.leaving.push_back(plugin);
        }
    }
    plan.confirm = plan.blocked.empty() && !plan.leaving.empty() && (track.id.empty() || track.modified);
    return plan;
}
}  // namespace daw
