#pragma once

#include "core/AudioSetup.h"
#include "core/Result.h"
#include "core/Status.h"

#include <vector>

namespace daw {
class IAudioSetup {
public:
    virtual ~IAudioSetup() = default;
    // Tipos de driver que esta máquina oferece (ASIO só se compilado com o SDK).
    virtual Result<std::vector<DriverKind>> drivers() const = 0;
    // Erro se nenhuma placa está aberta.
    virtual Result<AudioSetup> current() const = 0;
    // Troca o tipo e abre a placa padrão dele.
    virtual Status selectDriver(DriverKind kind) = 0;
    // Só valores que a placa atual aceita (ver current().bufferSizes).
    virtual Status setBufferSize(int samples) = 0;
    virtual Status setSampleRate(double hz) = 0;
    // Abre o painel do próprio driver (ver current().hasControlPanel) e reabre a placa depois.
    virtual Status showControlPanel() = 0;
};
}  // namespace daw
