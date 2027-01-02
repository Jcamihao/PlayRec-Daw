#pragma once

#include "core/Colour.h"
#include "core/Id.h"
#include "core/MonitorMode.h"
#include "core/Result.h"
#include "core/Status.h"
#include "core/TrackInfo.h"
#include "core/TrackKind.h"
#include <optional>
#include <string>
#include <vector>

namespace daw {
struct ChannelTrack {
    std::string name;
    std::string input;  // chave de core/InputChannels.h
    std::optional<Colour> colour{};
};

class ITracks {
public:
    virtual ~ITracks() = default;
    virtual Result<Id> add(TrackKind kind, const std::string& name) = 0;
    // Faixas de áudio já com nome e entrada, todas num só desfazer; nem armadas nem com monitor.
    virtual Status addForInputs(const std::vector<ChannelTrack>& tracks) = 0;
    virtual Status remove(Id track) = 0;
    // Todas num só desfazer; id que sai junto com o grupo dele não é erro.
    virtual Status removeAll(const std::vector<Id>& tracks) = 0;
    virtual Status rename(Id track, const std::string& name) = 0;
    virtual Status move(Id track, int index) = 0;
    virtual Status arm(Id track, bool armed) = 0;
    virtual Status setColour(Id track, std::optional<Colour> colour) = 0;  // nullopt = padrão
    // Ícone da faixa ou do grupo: id do catálogo de core/TrackIcon.h; nullopt = sem ícone.
    virtual Status setIcon(Id track, std::optional<std::string> icon) = 0;
    // Entrada desta faixa (nome como em devices); nullopt = padrão. Só faixas de áudio e MIDI.
    virtual Status setInput(Id track, std::optional<std::string> device) = 0;
    // Monitor de entrada da faixa de áudio ou MIDI (grupo recusa). Padrão off.
    virtual Status setMonitor(Id track, MonitorMode mode) = 0;
    virtual Result<std::vector<TrackInfo>> list() const = 0;
};
}  // namespace daw
