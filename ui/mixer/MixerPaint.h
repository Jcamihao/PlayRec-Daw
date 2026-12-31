#pragma once

#include "core/Effect.h"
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
inline constexpr float kStripGap = 4.0f;
inline constexpr float kSlotH = 24.0f;
inline constexpr float kThumbW = 34.0f;
// painel inferior (altura do mockup, 278 px): canal e master de 140 px fixos, sem esticar
inline constexpr float kBottomStripW = 140.0f;
inline constexpr float kMasterW = 140.0f;
// tela cheia (mockup Canais): canais e master de 120 px fixos; até 560 px de altura, do topo
inline constexpr float kTallStripW = 120.0f;
inline constexpr float kTallMasterW = 120.0f;
inline constexpr float kTallMaxH = 560.0f;
inline constexpr float kStripPad = 8.0f;     // margem antes do primeiro canal (tela cheia)
inline constexpr float kCardTop = 8.0f;      // topo do cartão do canal (tela cheia; acima fica a barra do grupo)

enum class MixAct { mute, solo, arm, pan, fader, peak, group, addAudio, addMidi, effect, effectList, effectAdd, instrument };

struct MixHit {
    juce::Rectangle<float> area;
    MixAct act = MixAct::mute;
    Id row = 0;
    double value = 0.0;  // valor atual (pan) ou posição do efeito, para o arrasto
    Id effect = 0;
};

// Nome de tela do efeito (título da especificação; sem tela, o nome do motor).
juce::String effectTitle(const EffectInfo& effect);
// Etiqueta que segue o mouse no arrasto de um efeito (mockup OrdemMixer), centrada em at.
void drawEffectChip(juce::Graphics& g, juce::Point<float> at, const juce::String& name);
// Espaço de efeito clicável; desligado fica apagado.
void drawEffectSlot(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& label, bool on);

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

// Peças do painel inferior em tamanho compacto (canal de 140 px).
void drawPeakMini(juce::Graphics& g, juce::Rectangle<float> area, std::optional<double> peakDb);
void drawLevelMini(juce::Graphics& g, juce::Rectangle<float> area, std::optional<double> levelDb);
// Escala à esquerda, fader e medidor; zone é a coluna inteira (68 px). Devolve a área do fader.
juce::Rectangle<float> drawFaderZone(juce::Graphics& g, juce::Rectangle<float> zone, double gainDb, std::optional<double> levelDb,
                                     std::optional<double> peakDb);
void drawCompactVisor(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text);

// Base comum: áreas clicáveis e arrastos de fader e pan. Um arrasto = um passo de desfazer.
class MixerSurface : public juce::Component {
public:
    explicit MixerSurface(Backend& backend);

    std::function<void(const daw::Status&)> onStatus;
    std::function<void()> onChanged;          // depois de escrever no projeto: reler já, sem esperar o tick
    std::function<void(Id)> onToggleGroup;    // seta do canal de grupo (tela cheia)
    std::function<void(TrackKind)> onAddTrack;  // botões do mixer vazio (tela cheia)
    std::function<void(Id effect)> onOpenEffect;
    // track e área do botão tocado (coordenadas deste componente): quem abre o menu ou a lista é o dono
    std::function<void(Id track, juce::Component& source, juce::Rectangle<int> area)> onAddEffect;
    std::function<void(Id track, juce::Component& source, juce::Rectangle<int> area)> onShowEffects;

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
    void paintEffectDrag(juce::Graphics& g);  // etiqueta do efeito arrastado, por cima de tudo

    Backend& backend_;
    std::vector<MixHit> hits_;

private:
    const MixHit* hitAt(juce::Point<float> at) const;

    bool dragging_ = false;
    bool dragMoved_ = false;
    MixHit drag_;
    float dragStartY_ = 0.0f;
    juce::Point<float> pointer_;
    juce::String dragName_;
};
}  // namespace daw::ui::mixer