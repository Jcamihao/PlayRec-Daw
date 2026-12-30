#pragma once

#include "core/MonitorMode.h"

#include <cstddef>

namespace daw {
// Trecho de timeline [start, end), em segundos, de um clipe de áudio da faixa.
struct AudioSpan {
    double start;
    double end;
};

// Verdadeiro se a posição cai em algum trecho. Início entra, fim sai.
// Sem alocação: serve à thread de áudio.
inline bool isOverAudio(double position, const AudioSpan* spans, std::size_t count) noexcept
{
    for (std::size_t i = 0; i < count; ++i) {
        if (position >= spans[i].start && position < spans[i].end) {
            return true;
        }
    }
    return false;
}

// Regra do dono. off nunca toca; on sempre toca; automatic toca, exceto enquanto a
// reprodução passa por cima de áudio da faixa. Parado não é passar por cima: automatic toca.
inline bool monitorAudible(MonitorMode mode, bool playing, bool overAudio) noexcept
{
    switch (mode) {
        case MonitorMode::on:
            return true;
        case MonitorMode::automatic:
            return !(playing && overAudio);
        case MonitorMode::off:
            break;
    }
    return false;
}
}  // namespace daw
