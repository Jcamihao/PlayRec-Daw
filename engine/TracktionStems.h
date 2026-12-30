#pragma once

#include "core/ports/IStems.h"
#include "engine/StemRunner.h"

#include <juce_core/juce_core.h>

#include <map>
#include <memory>
#include <mutex>

namespace daw {
class EngineContext;

// Separação de stems: roda o separador em segundo plano e, no fim, cria o grupo com uma faixa por stem.
class TracktionStems : public IStems {
public:
    explicit TracktionStems(EngineContext& context);
    ~TracktionStems() override;

    Status configure(const std::string& python, const std::string& script) override;
    Status start(Id clip, const StemOptions& options) override;
    Status cancel() override;
    StemStatus status() const override;

private:
    void finish(StemRunResult result);  // thread de mensagens
    Result<Id> apply(Id clip, const StemOptions& options, const std::string& source,
                     const std::map<std::string, std::string>& paths);
    void updateProgress(double fraction, const std::string& message);

    EngineContext& context_;
    mutable std::mutex mutex_;
    StemStatus status_;
    std::string python_ = "python";
    std::string script_ = "tools/stems/separar_stems.py";
    StemOptions options_;
    std::string source_;
    juce::File outDir_;
    std::unique_ptr<StemRunner> runner_;
    std::shared_ptr<int> alive_ = std::make_shared<int>(0);  // expirado = objeto destruído
};
}  // namespace daw
