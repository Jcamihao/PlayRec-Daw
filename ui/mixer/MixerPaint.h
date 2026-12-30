#pragma once

#include "core/Id.h"
#include "core/Status.h"
#include "core/TrackKind.h"
#include "ui/mixer/MixerRows.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace daw {
class Backend;
}

// Mixer (mockup Mixer.dc.html): medidas em px de design (escala 1). Cores e fontes vêm dos tokens.
namespace daw::ui::mixer {
inline constexpr float kHeaderH = 26.0f;
inline constexpr float kStripW = 120.0f;     // canal de largura fixa (tela cheia e painel inferior): não estica
inline constexpr float kStripGap = 4.0f;
inline constexpr float kMasterW = 120.0f;    // master na mesma medida dos canais
inline constexpr float kSlotH = 24.0f;
inline constexpr float kThumbW = 34.0f;
inline constexpr float kStripPad = 8.0f;     // margem antes do primeiro canal (tela cheia)
inline constexpr float kBodyH = 140.0f;      // painel inferior: altura do mixer
inline constexpr float kTallMaxH = 560.0f;   // tela cheia: altura máxima, alinhada ao topo
// tela cheia (mockup Canais)

enum class MixAct { mute, solo, arm, pan, fader, peak, group, addAudio, addMidi };

struct MixHit {
    juce::Rectangle<float> area;
    MixAct act = MixAct::mute;
    Id row = 0;
    double value = 0.0;  // valor atual (pan) para o arrasto
};

// Fader vertical: 0 dB em 70,8% da altura; mark desenha a marca de 0 dB.
void drawFader(juce::Graphics& g, juce::Rectangle<float> area, double gainDb, float thumbW, bool mark);
// Caixa do pico: "Pico" ou "Clip" (acima de 0 dB), valor ou "—" sem leitura.
void drawPeak(juce::Graphics& g, juce::Rectangle<float> area, std::optional<double> peakDb);
void drawLevel(juce::Graphics& g, juce::Rectangle<float> area, std::optional<double> levelDb);
void drawVisor(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text);
// Medidor estéreo: duas colunas iguais (o motor mede um sinal só).
void drawMeterPair(juce::Graphics& g, juce::Rectangle<float> area, float columnW, std::optional<double> levelDb,
                   std::optional<double> peakDb, float lampH = 5.0f);
void drawScale(juce::Graphics& g, juce::Rectangle<float> area, const std::vector<int>& marks, float fontPx = 15.0f);
// Botão de armar; desarmável só quando canArm (faixa de áudio sem entrada fica apagada).
void drawArm(juce::Graphics& g, juce::Rectangle<float> area, bool armed, bool canArm);
// Espaço de plugin com o nome; plugin ausente aparece em cor de aviso.
void drawSlot(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& plugin, float padX);
void drawPanKnob(juce::Graphics& g, juce::Rectangle<float> area, double pan, juce::Colour arc);
juce::String panLabel(double pan);
void drawKeyButton(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& label, const char* fill,
                   bool pressed, const char* ink);

// Painel inferior (140 px): canal e master usam as mesmas peças, em tamanho compacto.
namespace compact {
inline constexpr float kCardInsetY = 2.0f;  // folga do cartão em cima e embaixo
inline constexpr float kInset = 4.0f;       // margem interna (cartão de 120 px)
inline constexpr float kHeadH = 18.0f;      // cabeçalho com número e nome
inline constexpr float kReadY = 22.0f;      // pico e nível
inline constexpr float kZoneY = 40.0f;      // escala, fader e medidor
inline constexpr float kZoneH = 54.0f;
inline constexpr float kRowH = 14.0f;       // pan, visor e M S R
inline constexpr float kPanY = 98.0f;
inline constexpr float kKeysY = 114.0f;
inline constexpr float kFaderThumbW = 26.0f;
}  // namespace compact
// Devolvem a área clicável (pico) e a do fader.
juce::Rectangle<float> drawCompactReadings(juce::Graphics& g, juce::Rectangle<float> inner, std::optional<double> peakDb,
                                           std::optional<double> levelDb);
juce::Rectangle<float> drawCompactFader(juce::Graphics& g, juce::Rectangle<float> inner, double gainDb,
                                        std::optional<double> levelDb, std::optional<double> peakDb);
void drawCompactVisor(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text);

// Base comum: áreas clicáveis e arrastos de fader e pan. Um arrasto = um passo de desfazer.
class MixerSurface : public juce::Component {
public:
    explicit MixerSurface(Backend& backend);

    std::function<void(const daw::Status&)> onStatus;
    std::function<void()> onChanged;          // depois de escrever no projeto: reler já, sem esperar o tick
    std::function<void(Id)> onToggleGroup;    // seta do canal de grupo (tela cheia)
    std::function<void(TrackKind)> onAddTrack;  // botões do mixer vazio (tela cheia)

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

protected:
    virtual void onClick(const MixHit& hit) = 0;
    virtual bool setGain(const MixHit& hit, double db, bool continuing) = 0;
    virtual bool setPan(const MixHit& hit, double pan, bool continuing) = 0;
    void resetPeaks(std::optional<Id> row);  // nullopt = todos (duplo clique)
    void report(const daw::Status& status);
    void changed();

    Backend& backend_;
    std::vector<MixHit> hits_;

private:
    const MixHit* hitAt(juce::Point<float> at) const;

    bool dragging_ = false;
    bool dragMoved_ = false;
    MixHit drag_;
    float dragStartY_ = 0.0f;
};
}  // namespace daw::ui::mixer
