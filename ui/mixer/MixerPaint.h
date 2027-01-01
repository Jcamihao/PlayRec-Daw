#pragma once

#include "core/Effect.h"
#include "core/Id.h"
#include "core/MonitorMode.h"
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
// painel de baixo (mockup Mixer): canal de 100 px, vão de 4, master de 110
inline constexpr float kStripGap = 4.0f;
inline constexpr float kBottomStripW = 100.0f;
inline constexpr float kMasterW = 110.0f;
// tela cheia (mockup Canais): coluna de rótulos, canais de 120 px colados e master de 130
inline constexpr float kLabelW = 82.0f;
inline constexpr float kTallStripW = 120.0f;
inline constexpr float kTallMasterW = 130.0f;
inline constexpr float kFooterH = 30.0f;  // nome do canal na tela cheia

// rulerFader: o triângulo da régua do painel de baixo; fader: a tampa da tela cheia
enum class MixAct { mute, solo, arm, pan, fader, rulerFader, peak, group, addAudio, addMidi, effect, effectList, effectAdd, instrument, monitor, input };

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
// Espaço de efeito ou de plugin: nome, "+N" à direita e apagado quando desligado; ausente em cor de aviso.
void drawSlot(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& name, bool on, const juce::String& more,
              bool centred);
// Botão "+" de inserir efeito (fundo campo).
void drawAdd(juce::Graphics& g, juce::Rectangle<float> area, float fontPx);
// Pico: valor (−∞ sem sinal) com borda; acima de 0 dB fundo de gravação e triângulo.
void drawPeakValue(juce::Graphics& g, juce::Rectangle<float> area, std::optional<double> peakDb, float radius);
// Visor do volume; bordered = painel de baixo.
void drawVolume(juce::Graphics& g, juce::Rectangle<float> area, double gainDb, float fontPx, bool bordered);
// Monitor de entrada Off/Auto/On (o alto-falante só na tela cheia); registra um clique por opção.
void drawMonitor(juce::Graphics& g, juce::Rectangle<float> area, MonitorMode mode, Id row, bool hasInput, bool speaker,
                 std::vector<MixHit>& hits);
// Medidor estéreo do painel de baixo, na régua de MixerScale.h (o motor mede um sinal só).
void drawRulerMeter(juce::Graphics& g, juce::Rectangle<float> area, float columnW, std::optional<double> levelDb,
                    std::optional<double> peakDb);
// Régua com números e o triângulo do volume; registra o arrasto quando hits não é nulo.
void drawRulerFader(juce::Graphics& g, juce::Rectangle<float> area, double gainDb, Id row, std::vector<MixHit>& hits);
// Botão M/S/armar (.tecla): ligado ganha a lâmpada na base.
void drawKeyButton(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& label, float fontPx,
                   const char* fill, bool pressed, const char* ink);
void drawArm(juce::Graphics& g, juce::Rectangle<float> area, bool armed, bool canArm);
// Pan do painel de baixo (arco cheio e ponteiro) e da tela cheia (knob com pontilhado).
void drawPanArc(juce::Graphics& g, juce::Rectangle<float> area, double pan, juce::Colour arc);
void drawPanKnob(juce::Graphics& g, juce::Rectangle<float> area, double pan, juce::Colour arc);
juce::String panLabel(double pan);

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
    virtual double defaultGainDb() const { return 0.0; }  // para onde o duplo clique volta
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