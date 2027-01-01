#pragma once

#include "core/ports/IExporter.h"
#include "engine/EngineContext.h"

#include <memory>

namespace daw {
class EngineContext;

// Exporta a timeline (engine/ExportJob.cpp faz o trabalho em passos).
class TracktionExporter : public IExporter {
public:
    explicit TracktionExporter(EngineContext& context);
    ~TracktionExporter() override;

    Status exportWav(const std::filesystem::path& file) override;
    Status start(const ExportRequest& request) override;
    ExportProgress step() override;
    void cancel() override;
    Result<ExportSource> source() const override;
    std::string settings() const override;
    void setSettings(const std::string& text) override;

private:
    class Job;

    EngineContext& context_;
    std::unique_ptr<Job> job_;
};

// O que todo render precisa antes de começar (TracktionExporter.cpp).
Status checkAudioFilesReady(tracktion::Edit& edit);
void prepareRender(tracktion::Edit& edit);

// Trecho de uma faixa para um WAV novo, sem plugins de clipe e de faixa (áudio seco). Bloqueia até terminar.
Status renderDryRange(EngineContext& context, tracktion::Edit& edit, tracktion::AudioTrack& track,
                      tracktion::TimeRange range, const juce::File& file);
}  // namespace daw
