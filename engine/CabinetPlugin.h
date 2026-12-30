#pragma once

#include "core/Effect.h"
#include "core/EqDesign.h"
#include "core/Status.h"
#include "engine/Conversions.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Checa o .wav do IR antes de gravar o caminho: existe, lê, mono ou estéreo, até 20 s, sem NaN e não silencioso.
Status checkIrFile(const juce::File& file);

// Gabinete por resposta ao impulso: juce::dsp::Convolution, corte de graves e agudos, volume e mistura com o seco.
// Sem IR ativo o som passa limpo; o motivo fica em irInfo().
class CabinetPlugin : public tracktion::Plugin {
public:
    static constexpr const char* xmlTypeName = "dawCabinet";

    explicit CabinetPlugin(tracktion::PluginCreationInfo info);
    ~CabinetPlugin() override;

    // Grava o caminho no estado (undo) e carrega; vazio remove. Com arquivo, chamar só depois de checkIrFile.
    // Relê mesmo que o caminho não tenha mudado (o arquivo pode ter voltado ao disco).
    void setIrPath(const juce::String& path);
    // Caminho salvo no projeto (pode ser de um undo ou de um arquivo que sumiu).
    juce::String irPath() const { return irPath_.get(); }
    // Carrega o IR do caminho salvo se ele mudou desde a última vez. Thread de mensagens.
    void syncIr();
    IrInfo irInfo() const;
    // Ganho do IR carregado (sem cortes, volume nem mistura) em cada frequência. Vazio sem IR.
    std::vector<double> irResponseDb(const std::vector<double>& freqs) const;

    juce::String getName() const override { return "Gabinete IR"; }
    juce::String getPluginType() override { return xmlTypeName; }
    juce::String getSelectableDescription() override { return "Gabinete IR"; }
    int getNumOutputChannelsGivenInputs(int numInputChannels) override { return juce::jmin(numInputChannels, 2); }

    void initialise(const tracktion::PluginInitialisationInfo& info) override;
    void deinitialise() override {}
    void reset() override;
    void applyToBuffer(const tracktion::PluginRenderContext& fc) override;
    void restorePluginStateFromValueTree(const juce::ValueTree& v) override;
    void changed() override;

private:
    static constexpr int chunk = 512;      // tamanho máximo de processamento interno (preparado em initialise)
    static constexpr int filterStep = 32;  // passo de suavização dos cortes

    void clearState();
    void runConvolution(int n);
    void processChunk(juce::AudioBuffer<float>& dest, int start, int n, int channels);

    tracktion::ParameterWithStateValue volume_, lowCut_, highCut_, mixParam_;  // automatizáveis
    juce::CachedValue<juce::String> irPath_;                             // com undo, salvo no projeto

    // Nulo sem IR válido. Só a thread de mensagens troca, sob lock_; a de áudio usa com tryLock.
    std::unique_ptr<juce::dsp::Convolution> convolution_;
    juce::SpinLock lock_;
    juce::AudioBuffer<float> dry_{2, chunk}, wet_{2, chunk};
    BandFilter lowFilter_, highFilter_;
    juce::String loadedPath_;      // último caminho tentado
    bool reload_ = false;          // setIrPath pede nova leitura
    std::string error_;
    // Espectro do IR carregado, só da thread de mensagens (desenho da resposta).
    std::vector<double> power_;
    double binHz_ = 0.0, irRate_ = 0.0, irSeconds_ = 0.0;
    double sampleRate_ = 44100.0;
    double lowHz_ = 20.0, highHz_ = 20000.0;  // suavizados
    float gain_ = 1.0f, mix_ = 1.0f;          // suavizados (linear)
};
}  // namespace daw
