#pragma once

#include "core/AudioExport.h"
#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace daw {
struct ExportItem {
    std::optional<Id> track;  // nullopt: o Master (a música toda)
    std::filesystem::path file;
};

struct ExportRequest {
    std::vector<ExportItem> items;
    double fromBeat = 0.0;
    std::optional<double> toBeat;  // nullopt: até o fim do último clipe
    bool tail = true;              // continuar até o som dos efeitos sumir
    bool normalise = false;
    bool overwrite = false;  // só com a confirmação de quem pediu
    exporting::Encoding encoding;
};

struct ExportProgress {
    enum class State { idle, running, done, failed };
    State state = State::idle;
    double fraction = 0.0;  // do trabalho todo
    int item = 0;           // arquivo em andamento (de 0)
    std::uint64_t bytes = 0;  // tamanho somado dos arquivos gravados (done)
    int overPoints = 0;       // trechos acima de 0 dB (done)
    std::string error;        // failed
};

struct ExportSource {
    double endBeats = 0.0;  // fim do último clipe
    int sampleRate = 0;     // do dispositivo de saída (a "taxa do projeto")
};

// Exportação em passos, na thread do loop de mensagens: start, step até sair de running (ou cancel).
// Nada é gravado no destino antes de todos os arquivos estarem prontos: cancelar ou falhar não toca neles.
class IExporter {
public:
    virtual ~IExporter() = default;
    virtual Status exportWav(const std::filesystem::path& file) = 0;  // Master, 24 bits, sem cauda; bloqueia
    virtual Status start(const ExportRequest& request) = 0;
    virtual ExportProgress step() = 0;  // trabalha por algumas dezenas de ms
    virtual void cancel() = 0;          // apaga o que foi feito
    virtual Result<ExportSource> source() const = 0;
    // Ajustes da janela, guardados no projeto (texto de core/AudioExport.h).
    virtual std::string settings() const = 0;
    virtual void setSettings(const std::string& text) = 0;
};
}  // namespace daw
