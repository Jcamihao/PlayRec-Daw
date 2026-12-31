#pragma once

#include "core/Effect.h"
#include "core/EqDesign.h"
#include "core/Status.h"
#include "engine/Conversions.h"

#include <memory>
#include <string>
#include <vector>

// Interno ao engine/: não incluir de app/.
namespace daw {
struct BandDefault {
    BandType type;
    double freq;
    double q;
};

// Um tipo de EQ de bandas por entrada: 3, 5, 8 ou gráfico de 10, 15, 31 bandas.
struct BandLayout {
    EffectKind kind;
    std::string xmlType;
    std::string name;
    std::vector<BandDefault> bands;
};

const BandLayout* bandLayoutOf(EffectKind kind);

// EQ paramétrico de bandas (filtros RBJ e cortes Butterworth em core/EqDesign.h).
// Automatizáveis: bN-freq, bN-gain, bN-q e out (ganho de saída). Ajustes sem automação: bN-type, bN-slope, bN-on.
class BandEqPlugin : public tracktion::Plugin {
public:
    BandEqPlugin(tracktion::PluginCreationInfo info, const BandLayout& layout);
    ~BandEqPlugin() override;

    EffectKind kind() const { return layout_.kind; }
    std::vector<BandSettings> currentSettings() const;

    // Ajustes sem automação: checagem antes de gravar (para não abrir undo à toa), depois a escrita.
    bool isSetting(const std::string& key) const;
    Status checkSetting(const std::string& key, double value) const;
    void writeSetting(const std::string& key, double value);
    void listSettings(std::vector<EffectParamInfo>& out) const;

    juce::String getName() const override { return toJuceString(layout_.name); }
    juce::String getPluginType() override { return toJuceString(layout_.xmlType); }
    juce::String getSelectableDescription() override { return toJuceString(layout_.name); }
    int getNumOutputChannelsGivenInputs(int numInputChannels) override { return juce::jmin(numInputChannels, 2); }

    void initialise(const tracktion::PluginInitialisationInfo& info) override;
    void deinitialise() override {}
    void reset() override;
    void applyToBuffer(const tracktion::PluginRenderContext& fc) override;
    void restorePluginStateFromValueTree(const juce::ValueTree& v) override;

private:
    struct Band {
        tracktion::ParameterWithStateValue freq, gain, q;  // automatizáveis
        juce::CachedValue<float> type, slope, on;          // com undo, sem automação
        double smFreq = 0.0, smGain = 0.0, smQ = 0.0;      // suavizados (rampa de 20 ms)
        bool primed = false;                               // smX já iniciados
        BandFilter filter;
    };

    BandSettings settingsOf(const Band& band) const;
    const BandLayout& layout_;
    std::vector<std::unique_ptr<Band>> bands_;
    double sampleRate_ = 44100.0;
    tracktion::ParameterWithStateValue out_;  // ganho de saída em dB, depois das bandas
    OutputGain outGain_;
};

// Registra os tipos de EQ de bandas no motor (chamar uma vez, ao criar o EngineContext).
void registerBandEqTypes(tracktion::PluginManager& manager);
}  // namespace daw
