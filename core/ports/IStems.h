#pragma once

#include "core/Id.h"
#include "core/Result.h"
#include "core/StemJob.h"
#include "core/StemWindow.h"
#include "core/Status.h"

#include <optional>
#include <string>
#include <vector>

namespace daw {
struct StemStatus {
    StemState state = StemState::idle;
    double progress = 0.0;  // 0..1, fração real do separador
    std::string message;    // último aviso do separador, ou o erro
    Id clip = 0;            // clipe de origem da separação atual
    Id group = 0;           // grupo criado quando state == done
    StemStage stage = StemStage::preparing;
    StemFailure failure = StemFailure::none;
    bool paused = false;  // esperando a gravação acabar
    std::optional<double> remaining;  // segundos
    StemOptions options;
    std::vector<std::string> saved;    // stems já gravados pelo separador
    std::vector<std::string> created;  // faixas criadas
    std::vector<std::string> silent;   // stems em silêncio
};

// O clipe de origem, como a janela mostra.
struct StemSource {
    std::string name;
    std::string file;
    double seconds = 0.0;
    int sampleRate = 0;
    int channels = 0;
    double freeMb = 0.0;  // livre no disco do projeto (0 = não se sabe)
};

class IStems {
public:
    virtual ~IStems() = default;
    // Caminho do Python e do script (tools/stems/separar_stems.py). Vazio = mantém o valor atual.
    virtual Status configure(const std::string& python, const std::string& script) = 0;
    // Separa em segundo plano. Uma por vez. Os stems vão para uma pasta nova dentro da pasta do projeto.
    virtual Status start(Id clip, const StemOptions& options) = 0;
    virtual Status cancel() = 0;
    virtual StemStatus status() const = 0;
    virtual void dismiss() = 0;  // resultado já mostrado: volta a parado
    virtual Result<StemSource> inspect(Id clip) const = 0;
    virtual bool installed(StemModel model) const = 0;  // o modelo já está no disco
};
}  // namespace daw
