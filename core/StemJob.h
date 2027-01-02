#pragma once

// Separação de stems: opções, protocolo do separador e nomes. Puro: sem motor, sem JUCE.
#include "core/JsonLine.h"
#include "core/Result.h"

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace daw {
// Detalhar (drumSplit, vocalsSplit, guitarSplit): partes finas de uma faixa já separada, não um modelo de 4 ou 6.
enum class StemModel { roformerHybrid, htdemucs4, htdemucs6, fission, drumSplit, vocalsSplit, guitarSplit };

// Nomes usados no console e no separador (tools/stems/separar_stems.py).
inline std::string stemModelName(StemModel model)
{
    switch (model) {
    case StemModel::htdemucs4: return "htdemucs";
    case StemModel::htdemucs6: return "htdemucs_6s";
    case StemModel::fission: return "stem_fission";
    case StemModel::drumSplit: return "drumsep";
    case StemModel::vocalsSplit: return "vocals_split";
    case StemModel::guitarSplit: return "guitar_split";
    case StemModel::roformerHybrid: break;
    }
    return "roformer_hybrid";
}

inline std::optional<StemModel> stemModelFromName(std::string_view name)
{
    if (name == "roformer_hybrid") return StemModel::roformerHybrid;
    if (name == "htdemucs") return StemModel::htdemucs4;
    if (name == "htdemucs_6s") return StemModel::htdemucs6;
    if (name == "stem_fission") return StemModel::fission;
    if (name == "drumsep") return StemModel::drumSplit;
    if (name == "vocals_split") return StemModel::vocalsSplit;
    if (name == "guitar_split") return StemModel::guitarSplit;
    return std::nullopt;
}

// Ordem das faixas criadas (a do design): bateria, baixo, voz, piano, guitarra, outros.
inline std::vector<std::string> stemsOf(StemModel model)
{
    if (model == StemModel::htdemucs6) {
        return {"drums", "bass", "vocals", "piano", "guitar", "other"};
    }
    if (model == StemModel::drumSplit) {
        return {"kick", "snare", "toms", "hihat", "ride", "crash"};
    }
    if (model == StemModel::vocalsSplit) {
        return {"lead", "back"};
    }
    if (model == StemModel::guitarSplit) {
        return {"solo", "base"};
    }
    return {"drums", "bass", "vocals", "other"};
}

// Nome, ícone (core/TrackIcon.h) e cor da paleta do tema de cada instrumento.
struct StemLook {
    std::string_view id, name, icon;
    int palette;
};

inline constexpr StemLook kStemLooks[] = {
    {"drums", "Bateria", "bateria", 17},     {"bass", "Baixo", "baixo", 18},
    {"vocals", "Voz", "microfone-de-estudio", 24}, {"piano", "Piano", "piano", 22},
    {"guitar", "Guitarra", "guitarra", 11},  {"other", "Outros", "colcheias", 12},
    // Detalhar: as peças da bateria, as partes da voz e da guitarra.
    {"kick", "Bumbo", "bumbo", 17},          {"snare", "Caixa", "caixa", 17},
    {"toms", "Tons e surdo", "tom", 17},     {"hihat", "Hi-hat", "chimbal", 17},
    {"ride", "Condução", "prato-de-conducao", 17}, {"crash", "Crash", "prato-de-ataque", 17},
    {"lead", "Principal", "microfone-de-estudio", 24}, {"back", "Back vocals", "coro", 24},
    {"solo", "Solo", "guitarra", 11},        {"base", "Base", "guitarra", 11},
};

inline StemLook stemLook(std::string_view id)
{
    for (const auto& look : kStemLooks) {
        if (look.id == id) return look;
    }
    return {id, id, "colcheias", 12};
}

// "Voz" -> "voz": sufixo do arquivo e do clipe (ensaio_voz).
inline std::string stemFileName(const std::string& source, std::string_view id)
{
    std::string suffix{stemLook(id).name};
    for (auto& c : suffix) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return source + "_" + suffix;
}

struct StemOptions {
    StemModel model = StemModel::roformerHybrid;
    std::vector<std::string> keep;  // vazio = todos os stems do modelo
    bool muteOriginal = true;
    bool gpu = false;
    bool skipSilent = false;
    std::string name;                            // nome do áudio; vazio = nome da faixa
    std::map<std::string, std::string> colours;  // stem -> "#RRGGBB" da faixa
    std::string groupColour;                     // cor da faixa original
};

// Confere e completa as opções: stem que não existe no modelo é erro; lista vazia vira todos.
inline Result<StemOptions> checkedOptions(StemOptions options)
{
    const auto known = stemsOf(options.model);
    if (options.keep.empty()) {
        options.keep = known;
    }
    for (const auto& stem : options.keep) {
        if (std::find(known.begin(), known.end(), stem) == known.end()) {
            return Error{"stem " + stem + " não existe no modelo " + stemModelName(options.model)};
        }
    }
    // Ordem fixa (a do modelo), sem repetidos.
    std::vector<std::string> ordered;
    for (const auto& stem : known) {
        if (std::find(options.keep.begin(), options.keep.end(), stem) != options.keep.end()) {
            ordered.push_back(stem);
        }
    }
    options.keep = ordered;
    return options;
}

// Dispositivo para o separador: "auto" deixa ele escolher GPU; "cpu" força CPU.
inline std::string deviceFor(bool gpu)
{
    return gpu ? "auto" : "cpu";
}

enum class StemEventKind { progress, stem, error, cancelled, done, unknown };

struct StemEvent {
    StemEventKind kind = StemEventKind::unknown;
    double pct = 0.0;
    std::string message;
    std::string name;
    std::string path;
};

// Uma linha do separador. nullopt se a linha não tem "type" (lixo, log de biblioteca).
inline std::optional<StemEvent> parseStemEvent(std::string_view line)
{
    const auto type = jsonString(line, "type");
    if (!type) {
        return std::nullopt;
    }
    StemEvent event;
    if (*type == "progress") event.kind = StemEventKind::progress;
    else if (*type == "stem") event.kind = StemEventKind::stem;
    else if (*type == "error") event.kind = StemEventKind::error;
    else if (*type == "cancelled") event.kind = StemEventKind::cancelled;
    else if (*type == "done") event.kind = StemEventKind::done;
    if (const auto pct = jsonNumber(line, "pct")) {
        event.pct = std::clamp(*pct, 0.0, 100.0);
    }
    event.message = jsonString(line, "message").value_or("");
    event.name = jsonString(line, "name").value_or("");
    event.path = jsonString(line, "path").value_or("");
    return event;
}

inline std::string stemGroupName(const std::string& source)
{
    return "Stems de " + source;
}

enum class StemState { idle, running, done, failed, cancelled };
}  // namespace daw
