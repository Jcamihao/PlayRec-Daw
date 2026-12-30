#pragma once

#include "core/RateBridge.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace nam {
class DSP;
}

// C++ puro (sem JUCE): testado em tests/nam/amp_model_test.cpp.
namespace daw {
// Um modelo .nam carregado, rodando na taxa dele dentro de um fluxo em outra taxa.
class AmpModel {
public:
    // Acompanha uma carga feita em outra thread: andamento de 0 a 100 e pedido de desistência.
    struct LoadControl {
        std::atomic<int> percent{0};
        std::atomic<bool> cancel{false};
    };

    static constexpr int kMaxBlock = 512;  // maior bloco por chamada de process

    // Aloca e aquece a rede: nunca chamar na thread de áudio. Nulo com o motivo em error.
    static std::unique_ptr<AmpModel> load(const std::filesystem::path& file, double hostRate, std::string& error,
                                          LoadControl* control = nullptr);
    ~AmpModel();

    // Mono, no lugar, n <= kMaxBlock. Não aloca.
    void process(float* data, int n);
    void reset();

    // Curva do próprio modelo (varredura feita na carga), em dB em cada frequência, com a média de 100 Hz a 5 kHz em 0.
    std::vector<double> response(const std::vector<double>& freqs) const;

    double modelRate() const { return modelRate_; }
    double hostRate() const { return hostRate_; }
    double latencySeconds() const { return bridge_.latencySeconds(); }
    // Linha da janela, ex.: "Só o amp. Rede Standard, 48 kHz."
    const std::string& detail() const { return detail_; }
    // Linha curta da peça, ex.: "Só o amp, Standard" (sem tamanho conhecido: "Só o amp, 48 kHz").
    const std::string& brief() const { return brief_; }

private:
    AmpModel();
    bool measure(LoadControl* control);  // false: desistiram

    std::unique_ptr<nam::DSP> dsp_;
    RateBridge bridge_;
    std::vector<float> output_;
    std::vector<double> transfer_;  // potência da resposta por raia da FFT da varredura
    std::string detail_;
    std::string brief_;
    double modelRate_ = 48000.0;
    double hostRate_ = 48000.0;
};
}  // namespace daw
