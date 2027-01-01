#pragma once

#include "core/Colour.h"
#include "core/Id.h"
#include "core/Quantisation.h"
#include "core/ports/ISession.h"
#include "ui/mixer/MixerRows.h"
#include "ui/widgets/Tint.h"

#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui::session {
// Clipe de slot lido das portas: nome, cor (a própria do clipe ou a da faixa, ou a padrão do tema).
struct SlotClip {
    Id id = 0;
    juce::String name;
    Tint tint;
    bool ownColour = false;  // cor escolhida no clipe (ícone de gota)
    std::optional<Colour> colour;  // cor própria, para o seletor
};

// Tudo que a Session mostra, lido de uma vez por atualização.
struct SessionModel {
    bool projectOpen = false;
    std::vector<ChannelModel> tracks;  // faixas de áudio e MIDI, na ordem da lista (grupos não aparecem aqui)
    ChannelModel master;
    int scenes = 0;        // linhas na tela: nunca menos que as 8 do mockup
    int engineScenes = 0;  // cenas que o projeto já tem; as demais nascem na primeira ação no slot
    Quantisation quantisation = Quantisation::none;
    std::map<std::pair<Id, int>, SlotClip> clips;      // (faixa, cena) -> clipe
    std::map<std::pair<Id, int>, LaunchState> launches;  // lançamentos em andamento
    std::set<Id> inSession;                             // faixas cujo som vem dos slots

    const SlotClip* clipAt(Id track, int scene) const;
    std::optional<LaunchState> launchAt(Id track, int scene) const;
    bool anyLaunchInScene(int scene) const;
    std::optional<int> sceneOf(Id track) const;  // cena lançada na faixa (tocando, na fila ou parando)
    bool timelineMuted(Id track) const;          // parada na Session: a timeline só volta no stop do transporte
};

SessionModel readSession(Backend& backend, bool hasInput);
}  // namespace daw::ui::session
