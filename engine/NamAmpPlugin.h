#pragma once

#include "core/Effect.h"
#include "core/EqDesign.h"
#include "core/NoiseGate.h"
#include "core/Status.h"
#include "engine/AmpModel.h"
#include "engine/Conversions.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Checa o .nam antes de gravar o caminho: existe e o NAM consegue carregar.
Status checkNamFile(const juce::File& file);

// Amp por modelo .nam: ganho de entrada, gate, rede, grave/médio/agudo e saída. Mono (soma os canais).
// Sem modelo (nenhum, ausente ou inválido) o som passa limpo; o motivo fica em modelInfo().
class NamAmpPlugin : public tracktion::Plugin {
public:
    static constexpr const char* xmlTypeName = "dawNamAmp";

    explicit NamAmpPlugin(tracktion::PluginCreationInfo info);
    ~NamAmpPlugin() override;

    // Grava o caminho no estado (undo) e carrega. Chamar só depois de checkNamFile.
    void setModelPath(const juce::String& path);
    // Carrega em outra thread. Quando fica pronto, na thread de mensagens: chama commit (abre o passo de desfazer),
    // grava o caminho e troca o modelo. Enquanto carrega o som passa limpo (o render segue com o modelo atual).
    void startLoad(const juce::String& path, std::function<void()> commit);
    void cancelLoad();  // o modelo e o caminho de antes ficam
    ModelLoad loadState() const;
    // Carrega o modelo do caminho salvo se o caminho ou a taxa mudaram. Thread de mensagens.
    void syncModel();
    IrInfo modelInfo() const;
    // Curva do modelo carregado; vazio sem modelo. Thread de mensagens.
    std::vector<double> modelResponse(const std::vector<double>& freqs) const
    {
        return model_ != nullptr ? model_->response(freqs) : std::vector<double>{};
    }
    EffectMeter meter() const;

    juce::String getName() const override { return "Amp NAM"; }
    juce::String getPluginType() override { return xmlTypeName; }
    juce::String getSelectableDescription() override { return "Amp NAM"; }
    int getNumOutputChannelsGivenInputs(int numInputChannels) override { return juce::jmin(numInputChannels, 2); }
    double getLatencySeconds() override { return model_ != nullptr ? model_->latencySeconds() : 0.0; }

    void initialise(const tracktion::PluginInitialisationInfo& info) override;
    void deinitialise() override {}
    void reset() override;
    void applyToBuffer(const tracktion::PluginRenderContext& fc) override;
    void restorePluginStateFromValueTree(const juce::ValueTree& v) override;
    void changed() override;

private:
    static constexpr int chunk = AmpModel::kMaxBlock;

    // O que a outra thread devolve.
    struct Loaded {
        std::unique_ptr<AmpModel> model;
        std::string error;
    };
    // O pedido em andamento (só a thread de mensagens).
    struct Request {
        juce::String path;
        juce::String previous;  // nam_path quando o pedido começou
        double rate = 0.0;
        std::function<void()> commit;
    };
    struct Notifier : juce::AsyncUpdater {
        std::function<void()> run;
        void handleAsyncUpdate() override { run(); }
    };
    void finishLoad();

    void clearState();
    void processChunk(juce::AudioBuffer<float>& dest, int start, int n, int channels, bool bypass);

    tracktion::ParameterWithStateValue input_, bass_, mid_, treble_, gate_, output_;  // automatizáveis
    juce::CachedValue<juce::String> modelPath_;                                       // com undo, salvo no projeto

    // Nulo sem modelo válido. Só a thread de mensagens troca, sob lock_; a de áudio usa com tryLock.
    std::unique_ptr<AmpModel> model_;
    juce::SpinLock lock_;
    std::vector<float> mono_ = std::vector<float>(chunk, 0.0f);
    NoiseGate noiseGate_;
    BandFilter tone_[3];
    juce::String loadedPath_;  // último caminho tentado
    std::string error_;
    double sampleRate_ = 44100.0;
    double loadedRate_ = 0.0;
    float inGain_ = 1.0f, outGain_ = 1.0f;  // suavizados (linear)
    std::atomic<float> inDb_{-100.0f}, outDb_{-100.0f}, gateDb_{0.0f};  // entrada, depois do gate e ganho do gate
    std::atomic<unsigned> blocks_{0};
    Request request_;
    Notifier notifier_;
    LatestJob<Loaded> loader_;  // depois de notifier_: as threads dele o chamam
    std::atomic<bool> loading_{false};
    std::string loadError_;  // motivo da última carga em outra thread que falhou
};
}  // namespace daw
