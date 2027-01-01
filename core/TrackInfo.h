#pragma once

#include "core/Colour.h"
#include "core/GainDb.h"
#include "core/Id.h"
#include "core/MonitorMode.h"
#include "core/Pan.h"
#include "core/TrackKind.h"
#include <optional>
#include <string>

namespace daw {
struct TrackInfo {
    Id id;
    std::string name;
    TrackKind kind;
    GainDb gain;
    Pan pan;
    bool mute;
    bool solo;
    bool armed;
    std::optional<Id> group;      // grupo do nível de cima; nullopt no topo
    std::optional<Colour> colour;  // cor própria; nullopt = padrão
    std::optional<std::string> input;  // entrada desta faixa; nullopt = padrão
    MonitorMode monitor = MonitorMode::off;  // monitor de entrada
    std::optional<std::string> icon;         // id do ícone (core/TrackIcon.h); nullopt = sem ícone
    std::string stem;                        // instrumento, se veio de uma separação ("drums", "vocals"...)
};
}  // namespace daw
