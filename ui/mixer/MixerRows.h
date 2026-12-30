#pragma once

#include "core/Id.h"
#include "ui/widgets/Tint.h"

#include <juce_core/juce_core.h>

#include <functional>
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
    bool muted = false;
    bool solo = false;
    bool armed = false;
    bool canArm = false;  // MIDI sempre; áudio só com entrada de áudio aberta
    double gainDb = 0.0;
    double pan = 0.0;
    std::optional<double> levelDb;
    std::optional<double> peakDb;
    int childCount = 0;
    std::vector<juce::String> plugins;  // só nomes (porta de plugins)
};

// Estado do mixer: canais na ordem da timeline (faixas de grupo recolhido somem) e o master.
struct MixerModel {
    bool projectOpen = false;
    std::vector<ChannelModel> channels;
    ChannelModel master;
};

// groupShut diz se o grupo está recolhido; o mixer usa o mesmo estado da timeline.
MixerModel readMixer(Backend& backend, bool hasInput, const std::function<bool(Id)>& groupShut);
}  // namespace daw::ui
