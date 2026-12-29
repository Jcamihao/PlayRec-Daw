#pragma once

#include "core/ports/IExporter.h"

namespace daw {
class EngineContext;

// Exporta só a timeline, em WAV 24 bits, com o volume master. Bloqueia até terminar.
class TracktionExporter : public IExporter {
public:
    explicit TracktionExporter(EngineContext& context) : context_(context) {}

    Status exportWav(const std::filesystem::path& file) override;

private:
    EngineContext& context_;
};
}  // namespace daw
