#pragma once

#include "core/Instrument.h"
#include "core/SamplerEngine.h"
#include "engine/Conversions.h"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Drum rack e Sampler SFZ. O estado fica no projeto (com undo). As amostras são lidas numa thread própria;
// a de áudio só troca de instrumento com tryLock e toca com core/SamplerEngine.h, sem alocar.
class InstrumentPlugin : public tracktion::Plugin {
public:
    static constexpr const char* xmlTypeName = "dawInstrument";

    explicit InstrumentPlugin(tracktion::PluginCreationInfo info);
    ~InstrumentPlugin() override;

    InstrumentKind kind() const;
    void setKind(InstrumentKind kind);  // só na criação, sem undo

    // Escritas no estado (entram na transação de undo aberta por quem chama).
    void setPadSample(int pad, const juce::String& path);  // vazio esvazia; ajustes voltam ao padrão
    bool hasPad(int pad) const;
    void setPadValue(int pad, const juce::String& key, double value);
    void setSfzPath(const juce::String& path);
    void cancelLoad();  // volta ao .sfz anterior
    void setValue(const juce::String& key, double value);
    void resetDefaults();

    InstrumentInfo info() const;  // tudo menos id e enabled
    std::vector<float> padWave(int pad, int points) const;
    void preview(int note, bool down);
    std::array<bool, 128> playing() const;
    void sync();        // pede a carga se o estado mudou (undo, projeto aberto)
    void waitLoaded();  // exportação: espera a carga terminar

    juce::String getName() const override;
    juce::String getPluginType() override { return xmlTypeName; }
    juce::String getSelectableDescription() override { return getName(); }
    bool isSynth() override { return true; }
    bool takesMidiInput() override { return true; }
    bool takesAudioInput() override { return true; }
    bool producesAudioWhenNoAudioInput() override { return true; }
    int getNumOutputChannelsGivenInputs(int numInputChannels) override { return juce::jmin(numInputChannels, 2); }
    double getTailLength() const override { return 1.0; }

    void initialise(const tracktion::PluginInitialisationInfo& info) override;
    void deinitialise() override;
    void reset() override;
    void midiPanic() override { reset(); }
    void applyToBuffer(const tracktion::PluginRenderContext& fc) override;
    void restorePluginStateFromValueTree(const juce::ValueTree& v) override;
    void valueTreeChanged() override;

private:
    struct PadSpec {
        juce::String file;
        double volume = 0.0, pan = 0.0, tune = 0.0;
        bool mute = false;
    };
    struct Spec {  // o que a thread de carga precisa
        InstrumentKind kind = InstrumentKind::drumRack;
        std::array<PadSpec, kDrumPads> pads;
        juce::String sfz;
    };
    struct Loaded {  // resultado da última carga, lido pela tela
        SfzState state = SfzState::empty;
        int progress = 0, keys = 0, layers = 0, missingSamples = 0;
        std::uint64_t bytes = 0;
        std::array<KeyZone, 128> zones{};
        std::array<bool, kDrumPads> padMissing{};
        std::array<std::shared_ptr<const sampler::Sample>, kDrumPads> padSamples;
        std::array<unsigned, kDrumPads> padRevision{};
    };

    Spec readSpec() const;
    juce::ValueTree padTree(int pad) const;
    void readValues();  // ajustes do SFZ para os atômicos da thread de áudio
    void loaderLoop();
    void load(const Spec& spec, std::uint64_t request);
    std::shared_ptr<const sampler::Sample> decode(const juce::File& file, std::optional<std::pair<long, long>>* loop);
    bool superseded(std::uint64_t request) const { return request != request_.load(); }
    void publish(std::unique_ptr<sampler::Instrument> next);

    // carga
    mutable std::mutex mutex_;  // pending_, loaded_, quit_
    std::condition_variable wake_, done_;
    std::optional<Spec> pending_;
    Loaded loaded_;
    bool quit_ = false, busy_ = false;
    std::atomic<std::uint64_t> request_{0};
    juce::String requested_;  // assinatura do último pedido (só a thread de mensagens)
    juce::String previousSfz_;
    struct Cached {
        std::weak_ptr<const sampler::Sample> sample;
        std::optional<std::pair<long, long>> loop;
    };
    std::map<juce::String, Cached> cache_;  // só a thread de carga

    // áudio
    juce::SpinLock audioLock_;  // instrument_ e voices_
    std::unique_ptr<sampler::Instrument> instrument_;
    sampler::Voices voices_;
    double sampleRate_ = 44100.0;
    std::array<std::atomic<float>, 7> values_{};  // na ordem de kSfzControls
    std::array<std::atomic<std::uint64_t>, 2> previewOn_{}, previewOff_{}, sounding_{};

    std::thread loader_;  // último membro: começa depois de tudo pronto
};
}  // namespace daw
