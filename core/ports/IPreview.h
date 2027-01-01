#pragma once

#include "core/Result.h"
#include "core/Status.h"

#include <filesystem>
#include <vector>

namespace daw {
struct SampleInfo {
    double seconds = 0.0;
    std::vector<float> peaks;  // 0..1, um por faixa da onda
};

// Pré-escuta do navegador: um arquivo por vez, fora do projeto (não entra no desfazer nem na exportação).
class IPreview {
public:
    virtual ~IPreview() = default;
    virtual Result<SampleInfo> inspect(const std::filesystem::path& file, int bins) = 0;  // bins 0: só a duração
    virtual Status play(const std::filesystem::path& file) = 0;
    virtual void stop() = 0;
    virtual bool playing() const = 0;
    virtual double progress() const = 0;  // 0..1 do arquivo que toca
    virtual void setGainDb(double db) = 0;
    virtual double gainDb() const = 0;
};
}  // namespace daw
