#pragma once

#include "core/Colour.h"
#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"
#include "core/TrackInfo.h"
#include "core/TrackKind.h"
#include <optional>
#include <string>
#include <vector>

namespace daw {
class ITracks {
public:
    virtual ~ITracks() = default;
    virtual Result<Id> add(TrackKind kind, const std::string& name) = 0;
    virtual Status remove(Id track) = 0;
    virtual Status rename(Id track, const std::string& name) = 0;
    virtual Status move(Id track, int index) = 0;
    virtual Status arm(Id track, bool armed) = 0;
    virtual Status setColour(Id track, std::optional<Colour> colour) = 0;  // nullopt = padrão
    // Entrada desta faixa (nome como em devices); nullopt = padrão. Só faixas de áudio e MIDI.
    virtual Status setInput(Id track, std::optional<std::string> device) = 0;
    virtual Result<std::vector<TrackInfo>> list() const = 0;
};
}  // namespace daw
