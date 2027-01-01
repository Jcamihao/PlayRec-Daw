#pragma once

#include "core/ports/IExporter.h"
#include "engine/EngineContext.h"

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

// Trecho de uma faixa para um WAV novo, sem plugins de clipe e de faixa (áudio seco). Bloqueia até terminar.
Status renderDryRange(EngineContext& context, tracktion::Edit& edit, tracktion::AudioTrack& track,
                      tracktion::TimeRange range, const juce::File& file);
}  // namespace daw
