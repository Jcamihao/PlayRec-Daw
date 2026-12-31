#pragma once

#include "core/Id.h"
#include "core/Instrument.h"
#include "core/InstrumentChoice.h"
#include "core/Result.h"
#include "core/Status.h"

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace daw {
class IInstruments {
public:
    virtual ~IInstruments() = default;
    // Instrumento da faixa MIDI, sempre antes dos efeitos. Uma faixa tem no máximo um.
    virtual Result<Id> add(Id track, InstrumentKind kind) = 0;
    virtual std::optional<Id> on(Id track) const = 0;  // instrumento da faixa, se houver
    virtual Status remove(Id instrument) = 0;
    // Instrumento da faixa, seja do PlayRec ou VST.
    virtual TrackInstrument current(Id track) const = 0;
    // Põe, troca ou tira (source none) num só passo de desfazer; os efeitos ficam. Se o novo não abrir,
    // nada muda e o erro volta.
    virtual Status choose(Id track, const InstrumentChoice& choice) = 0;
    virtual Status setEnabled(Id instrument, bool enabled) = 0;
    virtual Result<InstrumentInfo> info(Id instrument) const = 0;

    // Drum rack. Arquivo vazio esvazia o pad. Sample novo entra com volume 0 dB, pan C e tom 0.
    virtual Status setPadSample(Id instrument, int pad, const std::filesystem::path& file) = 0;
    virtual Status setPad(Id instrument, int pad, const std::string& key, double value, bool continuing = false) = 0;
    // Picos (0 a 1) da onda do pad em "points" colunas; vazio sem sample carregado.
    virtual std::vector<float> padWave(Id instrument, int pad, int points) const = 0;

    // Sampler SFZ. Carrega fora da thread de áudio; o andamento sai em info(). Caminho vazio remove.
    virtual Status setSfz(Id instrument, const std::filesystem::path& file) = 0;
    virtual Status cancelLoad(Id instrument) = 0;  // volta ao arquivo anterior
    virtual Status setValue(Id instrument, const std::string& key, double value, bool continuing = false) = 0;

    // Todos os ajustes no padrão, num passo de desfazer.
    virtual Status resetDefaults(Id instrument) = 0;

    // Toque pelo mouse (vale com o transporte parado) e as notas que estão soando (bit n = nota n).
    virtual void preview(Id instrument, int note, bool down) = 0;
    virtual std::array<bool, 128> playing(Id instrument) const = 0;
};
}  // namespace daw
