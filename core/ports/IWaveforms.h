#pragma once

#include "core/Id.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace daw {
struct WavePeak {
    float min = 0.0f;
    float max = 0.0f;
};

// Forma de onda real dos clipes de áudio. Os picos são lidos do arquivo em segundo plano.
class IWaveforms {
public:
    virtual ~IWaveforms() = default;
    // Um pico por coluna do trecho [from, to] do clipe (frações de 0 a 1). Trecho ainda não lido vem zerado.
    // nullopt: o clipe não existe, não é de áudio ou o arquivo não abre.
    virtual std::optional<std::vector<WavePeak>> peaks(Id clip, double from, double to, int columns) = 0;
    virtual std::int64_t revision() const = 0;  // muda enquanto há picos chegando: a tela repinta
};
}  // namespace daw
