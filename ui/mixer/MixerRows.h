#pragma once

#include "core/Effect.h"
#include "core/Id.h"
#include "core/MonitorMode.h"
#include "ui/widgets/Tint.h"

#include <juce_core/juce_core.h>

#include <functional>
#include <string>
#include <optional>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// Um canal do mixer (faixa ou grupo) lido das portas. Sem leitura (grupo) = nullopt: o medidor fica vazio.
struct ChannelModel {
    Id id = 0;
    bool group = false;
    bool midi = false;
    bool child = false;   // faixa dentro de grupo
    int number = 0;       // número da faixa (grupos não têm)
    juce::String name;
    Tint tint;
    std::optional<std::string> icon;  // id do ícone (core/TrackIcon.h); nullopt = sem ícone
    MonitorMode monitor = MonitorMode::off;
    bool hasInput = false;   // há entrada de áudio aberta
    juce::String input;      // entrada própria da faixa de áudio; vazia = padrão
    juce::String automation;  // alvo mostrado na linha de automação; vazio = nenhum
    bool muted = false;
    bool solo = false;
    bool armed = false;
    bool canArm = false;  // MIDI sempre; áudio só com entrada de áudio aberta
    double gainDb = 0.0;
    double pan = 0.0;
    std::optional<double> levelDb;
    std::optional<double> peakDb;
    int childCount = 0;
    bool selected = false;   // faixa selecionada na timeline
    bool shut = false;       // grupo recolhido
    bool outOfSolo = false;  // outra faixa está em solo
    juce::String childNames;
    std::vector<juce::String> plugins;  // só nomes (porta de plugins); ausente termina em kMissing
    std::vector<EffectInfo> effects;    // efeitos nativos, na ordem do som (faixa e grupo)
    juce::String instrument;            // faixa MIDI: primeiro espaço do canal; falha termina em kMissing
};

// Estado do mixer: canais na ordem da timeline (faixas de grupo recolhido somem) e o master.
struct MixerModel {
    bool projectOpen = false;
    std::vector<ChannelModel> channels;
    ChannelModel master;
};

inline const char* const kMissing = " (ausente)";  // sufixo do motor para plugin não carregado

// groupShut diz se o grupo está recolhido; o mixer usa o mesmo estado da timeline.
MixerModel readMixer(Backend& backend, bool hasInput, const std::function<bool(Id)>& groupShut,
                     std::optional<Id> selected);
}  // namespace daw::ui
