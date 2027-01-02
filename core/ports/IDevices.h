#pragma once

#include "core/DeviceInfo.h"
#include "core/DeviceStatus.h"
#include "core/InputChannels.h"
#include "core/MidiEvent.h"
#include "core/Result.h"
#include "core/Status.h"
#include <functional>
#include <string>
#include <vector>

namespace daw {
class IDevices {
public:
    virtual ~IDevices() = default;
    virtual Result<std::vector<DeviceInfo>> list() const = 0;
    virtual DeviceStatus status() const = 0;  // não revarre as placas: barato para a tela
    // Canais mono e pares que a placa aberta oferece a uma faixa de áudio; vazio sem entrada.
    virtual std::vector<InputChannel> inputChannels() const = 0;
    virtual Status selectOutput(const std::string& name) = 0;
    virtual Status selectInput(const std::string& name) = 0;
    virtual Status enableMidiInput(const std::string& name) = 0;
    virtual Status disableMidiInput(const std::string& name) = 0;
    // 16, 24 ou 32 (ponto flutuante); vale para as próximas gravações.
    virtual void setRecordBits(int bits) = 0;
    // CC e notas das portas ativas, entregues na thread de mensagens (mapa de controles). Vazio desliga.
    virtual void setMidiListener(std::function<void(const MidiEvent&)> listener) = 0;
};
}  // namespace daw
