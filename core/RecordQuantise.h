#pragma once

#include <algorithm>
#include <cmath>

// "Acertar o MIDI ao gravar": só o começo da nota vai para a grade; a duração fica. Puro.
namespace daw {
// Grade em tempos (semínimas) de uma figura: 4 = 1/4, 8 = 1/8... Zero (ou outro valor) = desligado.
inline double recordGridBeats(int division)
{
    return division == 4 || division == 8 || division == 16 || division == 32 ? 4.0 / division : 0.0;
}

// start e offset em tempos do conteúdo do clipe; origin = posição na timeline do tempo zero do conteúdo.
// A nota nunca vai para antes do começo visível do clipe (offset).
inline double snapRecordedStart(double start, double origin, double offset, double grid)
{
    if (!(grid > 0.0)) {
        return start;
    }
    return std::max(offset, std::round((origin + start) / grid) * grid - origin);
}
}  // namespace daw
