#pragma once

#include "core/MonitorGate.h"
#include "core/MonitorMode.h"
#include "engine/MonitorBlock.h"

#include <tracktion_engine/tracktion_engine.h>

#include <atomic>
#include <vector>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Plugin interno de monitor: fica no início da cadeia de cada faixa de áudio e soma a entrada física
// da faixa (dawInput) ao sinal, antes dos outros plugins. Não é ExternalPlugin, então não aparece nas
// listas de plugins do usuário. Regra do gate em core/MonitorGate.h.
class MonitorPlugin : public tracktion::Plugin {
public:
    explicit MonitorPlugin(tracktion::PluginCreationInfo info);
    ~MonitorPlugin() override;

    static const char* xmlTypeName;
    static const char* getPluginName() { return "Monitor de entrada"; }

    juce::String getName() const override;
    juce::String getPluginType() override;
    void initialise(const tracktion::PluginInitialisationInfo&) override;
    void deinitialise() override;
    void applyToBuffer(const tracktion::PluginRenderContext&) override;
    bool takesAudioInput() override { return true; }
    // Sem isso o Tracktion pula a cadeia quando não há áudio de clipe, e o monitor some.
    bool producesAudioWhenNoAudioInput() override { return true; }
    bool canBeMoved() override { return false; }
    bool canBeDisabled() override { return false; }
    // Sem clipe, sem parâmetro e sem arquivo: nada a exportar nem reatribuir.
    juce::String getSelectableDescription() override { return getName(); }
    juce::Array<ReferencedItem> getReferencedItems() override { return {}; }
    void reassignReferencedItem(const ReferencedItem&, tracktion::ProjectItemID, double) override {}

    // Consumidor da entrada: o caminho de áudio entrega os blocos por aqui (e o teste sintético também).
    tracktion::InputDeviceInstance::Consumer& inputConsumer() noexcept { return tap_; }

    // Só a thread de mensagens chama o que segue.
    void setMode(MonitorMode mode) noexcept;
    // Publica os trechos de áudio da faixa só quando mudam.
    void setSpans(const std::vector<AudioSpan>& spans);
    // Liga a entrada (nullptr desliga). live: instâncias vivas agora; só remove o consumidor de uma delas.
    void bindInput(tracktion::InputDeviceInstance* input, const juce::Array<tracktion::InputDeviceInstance*>& live);

private:
    // Recebe o bloco da entrada na mesma chamada de áudio em que o grafo roda.
    struct InputTap : tracktion::InputDeviceInstance::Consumer {
        void acceptInputBuffer(choc::buffer::ChannelArrayView<float> input) override { block.store(input); }
        MonitorBlock block;
    };

    InputTap tap_;
    std::atomic<int> mode_{static_cast<int>(MonitorMode::off)};
    MonitorSpans spans_;
    std::vector<AudioSpan> lastSpans_;  // só thread de mensagens
    tracktion::InputDeviceInstance* bound_ = nullptr;
    tracktion::Edit* owner_ = nullptr;  // Edit dono da faixa: a destruição solta a entrada por ele
};
}  // namespace daw
