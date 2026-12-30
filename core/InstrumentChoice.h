#pragma once

#include "core/Id.h"
#include "core/PluginDesc.h"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Escolha do instrumento de uma faixa MIDI: a lista do menu, a busca, os avisos e os textos da carga.
// Regras de tela sem JUCE (mockups MenuInstrumento, FolhaEscolha e FolhaCarga).
namespace daw {
enum class InstrumentSource { none, drumRack, sfz, vst };

struct InstrumentChoice {
    InstrumentSource source = InstrumentSource::none;
    std::string identifier;  // só VST
    std::string name = "Sem instrumento";
};

// Instrumento que está na faixa. source == none: faixa sem instrumento.
struct TrackInstrument {
    Id id = 0;
    InstrumentSource source = InstrumentSource::none;
    std::string identifier;  // só VST
    std::string name = "Sem instrumento";
    bool missing = false;  // VST salvo no projeto que não abriu
};

inline bool sameInstrument(const InstrumentChoice& choice, const TrackInstrument& current)
{
    return choice.source == current.source &&
           (choice.source != InstrumentSource::vst || choice.identifier == current.identifier);
}

inline std::string instrumentType(InstrumentSource source)
{
    switch (source) {
        case InstrumentSource::drumRack: return "16 pads, samples";
        case InstrumentSource::sfz: return "Piano e amostras";
        case InstrumentSource::vst: return "VST3";
        case InstrumentSource::none: break;
    }
    return {};
}

inline InstrumentChoice builtInInstrument(InstrumentSource source)
{
    return {source, {}, source == InstrumentSource::sfz ? "Sampler SFZ" : "Drum rack"};
}

// Minúsculas e sem os acentos do português (UTF-8), para a busca.
inline std::string searchKey(const std::string& text)
{
    static const std::pair<const char*, char> accents[] = {
        {"á", 'a'}, {"à", 'a'}, {"â", 'a'}, {"ã", 'a'}, {"ä", 'a'}, {"é", 'e'}, {"ê", 'e'}, {"í", 'i'},
        {"ó", 'o'}, {"ô", 'o'}, {"õ", 'o'}, {"ö", 'o'}, {"ú", 'u'}, {"ü", 'u'}, {"ç", 'c'}, {"Á", 'a'},
        {"À", 'a'}, {"Â", 'a'}, {"Ã", 'a'}, {"É", 'e'}, {"Ê", 'e'}, {"Í", 'i'}, {"Ó", 'o'}, {"Ô", 'o'},
        {"Õ", 'o'}, {"Ú", 'u'}, {"Ç", 'c'}};
    std::string out;
    for (std::size_t i = 0; i < text.size();) {
        const auto found = std::find_if(std::begin(accents), std::end(accents), [&](const auto& accent) {
            return text.compare(i, 2, accent.first) == 0;
        });
        if (found != std::end(accents)) {
            out += found->second;
            i += 2;
            continue;
        }
        const char c = text[i++];
        out += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    return out;
}

struct InstrumentGroup {
    std::string title;
    std::vector<InstrumentChoice> items;
};

// "Do PlayRec" primeiro, depois os VST de instrumento por nome. A busca vale no nome e no tipo; grupo vazio some.
inline std::vector<InstrumentGroup> instrumentGroups(const std::vector<PluginDesc>& plugins, const std::string& query)
{
    InstrumentGroup own{"Do PlayRec",
                        {builtInInstrument(InstrumentSource::drumRack), builtInInstrument(InstrumentSource::sfz)}};
    InstrumentGroup vst{"Plugins VST", {}};
    for (const auto& plugin : plugins) {
        if (plugin.instrument) {
            vst.items.push_back({InstrumentSource::vst, plugin.identifier, plugin.name});
        }
    }
    std::stable_sort(vst.items.begin(), vst.items.end(),
                     [](const auto& a, const auto& b) { return searchKey(a.name) < searchKey(b.name); });
    const auto first = query.find_first_not_of(' ');
    const auto key = searchKey(first == std::string::npos ? std::string{}
                                                          : query.substr(first, query.find_last_not_of(' ') - first + 1));
    std::vector<InstrumentGroup> groups;
    for (auto* group : {&own, &vst}) {
        if (!key.empty()) {
            auto& items = group->items;
            items.erase(std::remove_if(items.begin(), items.end(),
                                       [&](const auto& item) {
                                           return searchKey(item.name).find(key) == std::string::npos &&
                                                  searchKey(instrumentType(item.source)).find(key) == std::string::npos;
                                       }),
                        items.end());
        }
        if (!group->items.empty()) {
            groups.push_back(std::move(*group));
        }
    }
    return groups;
}

// Aviso que aparece embaixo depois de uma escolha.
// Onde o instrumento arrastado do navegador está: fora da timeline, no espaço vazio ou sobre uma faixa.
struct DropSpot {
    bool inside = false;
    std::optional<Id> track;
    bool midi = false;
    std::string name;        // nome da faixa
    TrackInstrument current;  // instrumento dela
};

// Frase que acompanha o ponteiro no arrasto (mockup InsArrasta).
inline std::string dropHint(const InstrumentChoice& choice, const DropSpot& spot)
{
    if (!spot.inside) {
        return "Solte numa faixa MIDI ou no espaço vazio";
    }
    if (!spot.track) {
        return "Criar uma faixa MIDI";
    }
    if (!spot.midi) {
        return spot.name + " é de áudio. Solte fora das faixas para criar uma";
    }
    if (spot.current.source == InstrumentSource::none) {
        return "Pôr em " + spot.name;
    }
    return sameInstrument(choice, spot.current) ? "Já está em " + spot.name
                                                : "Trocar " + spot.current.name + " em " + spot.name;
}

struct InstrumentNotice {
    enum class Action { none, undo, retry, createTrack };
    std::string title, detail, button, shortcut;
    bool alert = false;
    Action action = Action::none;
};

// previous vazio: a faixa não tinha instrumento.
inline InstrumentNotice noticePlaced(const std::string& name, const std::string& track, const std::string& previous)
{
    return {name + " em " + track,
            previous.empty() ? std::string{"A faixa já pode tocar."} : "No lugar de " + previous + ". Os efeitos ficaram.",
            "Desfazer", "Ctrl+Z", false, InstrumentNotice::Action::undo};
}

inline InstrumentNotice noticeRemoved(const std::string& track)
{
    return {track + " ficou sem instrumento", "As notas e os efeitos ficaram.", "Desfazer", "Ctrl+Z", false,
            InstrumentNotice::Action::undo};
}

inline InstrumentNotice noticeFailed(const std::string& name, const std::string& previous, const std::string& track)
{
    return {name + " não abriu", previous + " continua em " + track + ".", "Tentar de novo", {}, true,
            InstrumentNotice::Action::retry};
}

inline InstrumentNotice noticeAudioTrack(const std::string& track)
{
    return {track + " é uma faixa de áudio", "Instrumento só entra em faixa MIDI.", "Criar faixa MIDI", {}, true,
            InstrumentNotice::Action::createTrack};
}

inline InstrumentNotice noticeRecording()
{
    return {"Pare a gravação para editar", "Enquanto grava, o instrumento não troca.", {}, {}, true,
            InstrumentNotice::Action::none};
}

// Instrumento VST abrindo (ou que não abriu) numa faixa.
struct InstrumentLoad {
    static constexpr double kSlowSeconds = 10.0;
    InstrumentChoice next;
    std::string previous;  // nome do que segue tocando; vazio = a faixa estava sem instrumento
    double started = 0.0;  // relógio em segundos de quem chama
    bool failed = false;

    bool slow(double now) const { return !failed && now - started >= kSlowSeconds; }
    std::string title() const { return failed ? next.name + " não abriu" : "Carregando " + next.name; }
    std::string detail(double now) const
    {
        if (failed) {
            return "O plugin deu erro ao abrir. A faixa está em silêncio, e as notas continuam aqui.";
        }
        const std::string wait = previous.empty() ? std::string{"A faixa toca quando terminar."}
                                                  : previous + " segue tocando até terminar.";
        return slow(now) ? "Está demorando mais que o normal. " + wait : wait;
    }
};
}  // namespace daw
