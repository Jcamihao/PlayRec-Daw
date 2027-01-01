#pragma once

// Lista do navegador de timbres: busca, favoritos, grupos e estado vazio. Sem JUCE: testada em tests/timbre_list_test.cpp.
#include "core/Timbre.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace daw::ui::timbres {
struct ListState {
    std::string search;  // o texto como foi digitado
    bool favoritesOnly = false;
};

// Busca pronta para comparar: sem espaços nas pontas, sem caixa e sem acento. Vazio = sem busca.
inline std::string searchKey(std::string_view search)
{
    while (!search.empty() && search.front() == ' ') search.remove_prefix(1);
    while (!search.empty() && search.back() == ' ') search.remove_suffix(1);
    return foldName(search);
}

inline bool searching(const ListState& state)
{
    return !searchKey(state.search).empty();
}

// Um timbre aparece se passa pelo filtro de favoritos e o nome contém a busca.
inline bool shows(const TimbreInfo& timbre, const ListState& state)
{
    if (state.favoritesOnly && !timbre.favorite) {
        return false;
    }
    const auto key = searchKey(state.search);
    return key.empty() || foldName(timbre.name).find(key) != std::string::npos;
}

inline std::vector<TimbreInfo> visibleTimbres(const std::vector<TimbreInfo>& all, const ListState& state)
{
    std::vector<TimbreInfo> out;
    for (const auto& timbre : all) {
        if (shows(timbre, state)) {
            out.push_back(timbre);
        }
    }
    return out;
}

// Nome do plugin como a cadeia e os diálogos mostram (o do design). VST3 usa o nome dele.
inline std::string pluginName(const TimbrePlugin& plugin)
{
    static const std::pair<const char*, const char*> names[] = {
        {"eq", "EQ"}, {"comp", "Compressor"}, {"reverb", "Reverb"}, {"delay", "Delay"}, {"eq3", "EQ 3"}, {"eq5", "EQ 5"},
        {"eq8", "EQ 8"}, {"geq10", "EQ gráfico"}, {"geq15", "EQ gráfico 15"}, {"geq31", "EQ gráfico 31"},
        {"ir", "Gabinete IR"}, {"drive", "Overdrive"}, {"amp", "Amplificador"}, {"gate", "Gate"},
        {"drum", "Drum rack"}, {"sfz", "Sampler SFZ"}, {"sampler", "Sampler"}};
    if (plugin.kind == "vst") {
        return plugin.name;
    }
    for (const auto& [kind, name] : names) {
        if (plugin.kind == kind) {
            return name;
        }
    }
    return plugin.kind;
}

// Dica junto do mouse ao arrastar um timbre. track vazio = o mouse não está sobre uma faixa.
inline std::string dropHint(const std::string& track, bool midiTrack, bool instrument, bool replaces)
{
    if (track.empty()) {
        return "Solte em cima de uma faixa";
    }
    if (instrument && !midiTrack) {
        return track + " é de áudio: só entra em faixa MIDI";
    }
    return (replaces ? "Trocar a cadeia de " : "Aplicar em ") + track;
}

// Dica do timbre numa faixa (botão pequeno, faixa recolhida e tira da cadeia).
inline std::string trackTip(const std::string& timbre, bool modified, bool missing)
{
    if (timbre.empty()) {
        return "Timbre: nenhum. Salvar ou escolher";
    }
    return "Timbre: " + timbre + (modified ? ", alterado" : "") + (missing ? ", falta plugin" : "");
}

struct Group {
    std::string name;
    std::vector<TimbreInfo> shown;  // já filtrados, na ordem do motor (nome)
    bool open = true;
};

inline bool isCollapsed(const std::vector<std::string>& collapsed, const std::string& group)
{
    for (const auto& name : collapsed) {
        if (name == group) {
            return true;
        }
    }
    return false;
}

// Os quatro grupos na ordem do navegador. Sem filtro, aparecem todos (se há timbres); com busca ou favoritos,
// só os que têm resultado. Com busca, todos abrem; sem busca, abre o que não foi recolhido à mão.
inline std::vector<Group> groupsOf(const std::vector<TimbreInfo>& all, const ListState& state,
                                   const std::vector<std::string>& collapsed)
{
    const bool filtered = searching(state) || state.favoritesOnly;
    std::vector<Group> out;
    for (const char* name : kTimbreGroups) {
        Group group{name, {}, false};
        for (const auto& timbre : all) {
            if (timbre.group == name && shows(timbre, state)) {
                group.shown.push_back(timbre);
            }
        }
        // Nome ▲: ordem por nome, sem depender da ordem de leitura do disco.
        std::stable_sort(group.shown.begin(), group.shown.end(), [](const TimbreInfo& a, const TimbreInfo& b) {
            return foldName(a.name) < foldName(b.name);
        });
        group.open = searching(state) || !isCollapsed(collapsed, name);
        if (filtered ? !group.shown.empty() : !all.empty()) {
            out.push_back(std::move(group));
        }
    }
    return out;
}

enum class Empty { none, noTimbres, noSearch, noFavorites };

// Estado vazio: nenhum timbre na pasta, ou nenhum resultado para a busca ou para os favoritos.
inline Empty emptyStateOf(std::size_t total, std::size_t shown, const ListState& state)
{
    if (shown > 0) {
        return Empty::none;
    }
    if (total == 0) {
        return Empty::noTimbres;
    }
    return searching(state) ? Empty::noSearch : Empty::noFavorites;
}
}  // namespace daw::ui::timbres
