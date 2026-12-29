#pragma once

#include "core/Id.h"
#include "core/LevelInfo.h"
#include "core/Status.h"
#include <vector>

namespace daw {
class ILevels {
public:
    virtual ~ILevels() = default;
    // Uma linha por faixa de áudio/MIDI, grupo e master. Vazio sem projeto.
    // O nível se mexe só com o transporte rodando; o pico fica até o reset.
    virtual std::vector<LevelInfo> levels() const = 0;
    virtual Status resetPeak(Id track) = 0;  // a tela chama no clique no medidor
    virtual Id masterId() const = 0;         // 0 sem projeto
};
}  // namespace daw
