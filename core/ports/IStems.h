#pragma once

#include "core/Id.h"
#include "core/Result.h"
#include "core/StemJob.h"
#include "core/Status.h"

#include <string>
#include <vector>

namespace daw {
struct StemStatus {
    StemState state = StemState::idle;
    double progress = 0.0;  // 0..1
    std::string message;    // último aviso do separador, ou o erro
    Id clip = 0;            // clipe de origem da separação atual
    Id group = 0;           // grupo criado quando state == done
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
};
}  // namespace daw
