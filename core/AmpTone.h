#pragma once

#include "core/EqDesign.h"

#include <array>

namespace daw {
// Grave, médio e agudo do amp: botões de 0 a 10; em 5 o filtro não faz nada. Cada passo vale 3 dB.
inline std::array<BandSettings, 3> ampTone(double bass, double mid, double treble)
{
    std::array<BandSettings, 3> bands{};
    bands[0].type = BandType::lowShelf;
    bands[0].freq = 150.0;
    bands[0].gainDb = (bass - 5.0) * 3.0;
    bands[1].type = BandType::bell;
    bands[1].freq = 650.0;
    bands[1].gainDb = (mid - 5.0) * 3.0;
    bands[2].type = BandType::highShelf;
    bands[2].freq = 3000.0;
    bands[2].gainDb = (treble - 5.0) * 3.0;
    return bands;
}
}  // namespace daw
