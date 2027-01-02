#pragma once

#include "core/StemJob.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

// Interno ao engine/: não incluir de app/.
namespace daw {
struct StemRunRequest {
    juce::String python;
    juce::String script;
    juce::File input;
    juce::File outDir;
    StemOptions options;
};

struct StemRunResult {
    bool ok = false;
    bool cancelled = false;
    std::string message;
    std::map<std::string, std::string> paths;  // stem -> caminho UTF-8
};

// Roda o separador como processo filho numa thread própria (nunca na thread de áudio).
// progress e finished rodam fora da thread de áudio; finished é entregue na thread de mensagens.
class StemRunner : private juce::Thread {
public:
    // saved: stem que o separador acabou de gravar (vazio nos avisos de andamento).
    using Progress = std::function<void(double fraction, std::string message, std::string saved)>;
    using Finished = std::function<void(StemRunResult result)>;

    StemRunner(StemRunRequest request, Progress progress, Finished finished);
    ~StemRunner() override;

    void start();
    // Cria o arquivo "cancelar" na pasta de saída (o script encerra os filhos e sai). Não bloqueia.
    // Chamado de novo, mata o processo (script travado).
    void cancel();
    void join();

private:
    void run() override;
    bool handleLine(const std::string& line, StemRunResult& result);
    void kill();
    // Entrada que não é WAV vira WAV dentro da pasta de saída (o separador só lê WAV).
    juce::File asWave(const juce::File& input) const;

    StemRunRequest request_;
    Progress progress_;
    Finished finished_;
    std::mutex mutex_;
    std::unique_ptr<juce::ChildProcess> child_;  // só durante a execução; guardado por mutex_
    std::atomic<bool> cancelRequested_{false};
    double fraction_ = 0.0;  // só da thread do runner
};
}  // namespace daw
