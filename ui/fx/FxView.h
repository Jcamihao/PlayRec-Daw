#pragma once

#include "core/Id.h"
#include "core/Status.h"
#include "ui/fx/FxGlue.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace daw::ui {
// EQ 8: tipo, inclinação e ligada de cada banda para o padrão ou o preset (passo de desfazer se continuing).
void applyBandSettings(Backend& backend, Id effect, bool preset, bool continuing);

// Cortes (graves e agudos) e notch não usam ganho.
bool bandHasGain(int type);

// Um efeito nativo na tela: peça compacta da cadeia (card) ou janela flutuante. Tudo vem de fx::Spec.
class FxView : public FxGlue {
public:
    static constexpr int kCardHeight = 228;

    FxView(Backend& backend, Id effect, const fx::Spec& spec, bool window);

    int preferredWidth() const override;
    int preferredHeight() const override;
    // Peça da cadeia alargada pelo usuário: o desenho (ou as células, sem desenho) ganha os pixels extras.
    void setExtraWidth(int extra) { extra_ = window_ ? 0 : extra; }

    // peça: arrasto pelo cabeçalho (0 início, 1 arrasto, 2 soltar, 3 cancelar). Posição na área da cadeia.
    std::function<void(int phase, juce::Point<int> at)> onPieceDrag;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;  // Q do ponto
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    struct Areas {
        juce::Rectangle<float> header, power, preset, previous, next, openWindow, menu, close;
        juce::Rectangle<float> sideA, sideB, copy, zero;  // só EQ 8 e gráficos
    };
    Areas areas() const;
    void readExtra() override;                // curva dos EQs
    void resetExtra(bool preset) override;    // tipo, inclinação, Q e liga das bandas
    bool matches(bool preset) const override;
    int lengthIndex() const;
    void paintGate(juce::Graphics& g, juce::Rectangle<float> area) const;
    double currentBpm();
    bool figureClick(juce::Point<float> p);  // botões Figura / ms (janela do delay)
    void paintFigures(juce::Graphics& g);
    bool typeClick(juce::Point<float> p);  // botões Overdrive / Distortion (janela)
    void paintTypes(juce::Graphics& g);
    void setType(int type);
    // Curva dos EQs (ui/fx/FxEq.cpp): pontos arrastáveis, fileira de bandas do EQ 8 e menu da banda.
    int eqBands() const;                       // 0 = o efeito não é EQ com curva
    bool bandRow() const { return spec_.bandButtons || spec_.bandFaders; }  // EQ 8 e gráficos: fileira de bandas e A/B
    juce::Rectangle<float> eqArea() const;     // área do desenho
    juce::Point<float> eqNode(int band) const;  // centro do ponto
    int eqNodeAt(juce::Point<float> p) const;   // -1 = nenhum
    juce::Rectangle<float> bandCell(int band) const;  // EQ 8 e gráficos: célula da banda, embaixo da curva
    void paintCompare(juce::Graphics& g) const;       // A, B, "Copiar para" e "Zerar"
    bool compareClick(juce::Point<float> p);
    std::map<std::string, double> values() const;     // todos os parâmetros do efeito
    void write(const std::map<std::string, double>& values);  // num passo de desfazer
    fx::AbCompare& compare() const;
    int bandCellAt(juce::Point<float> p) const;
    void layoutEq8();
    void readEq();                             // pontos, ajustes e curva vindos do motor
    void paintEqNodes(juce::Graphics& g) const;
    void paintEqAutomation(juce::Graphics& g) const;  // faixa do ganho automatizado em cima de cada ponto
    bool paintAutomationHint(juce::Graphics& g) const;
    void paintBands(juce::Graphics& g) const;
    void selectBand(int band);
    bool eqMouseDown(const juce::MouseEvent& e);
    void setEq(int band, const char* suffix, double value, bool continuing);
    void showBandMenu(int band);
    juce::Rectangle<float> fileArea() const;  // área do arquivo do gabinete (peça ou janela)
    juce::Rectangle<float> fileBox() const;   // faixa com nome e botões, em cima
    juce::Rectangle<float> fileZone() const;  // desenho ou aviso, embaixo
    juce::Rectangle<float> fileActionButton() const;
    juce::Rectangle<float> fileRemoveButton() const;
    bool fileClick(juce::Point<float> p);
    void paintFileIcon(juce::Graphics& g, juce::Point<float> at) const;
    void paintFile(juce::Graphics& g) const;
    struct AmpAreas {
        juce::Rectangle<float> box, name, previous, next, load, graph, meter;
    };
    AmpAreas ampAreas() const;
    bool ampClick(juce::Point<float> p);
    void paintAmp(juce::Graphics& g) const;
    void paintAmpLoading(juce::Graphics& g, const AmpAreas& a) const;

    float cardGraphW() const;
    int cellW() const;
    int extra_ = 0;
    int bandSel_ = 5;      // banda escolhida (EQ 8 e gráficos), 0 = banda 1
    static constexpr int kMaxBands = 31;
    std::array<fx::EqPoint, kMaxBands> points_{};  // frequência, ganho e Q de cada banda, lidos do motor
    enum class EqDrag { none, node, value };
    EqDrag eqDragging_ = EqDrag::none;
    int eqDragBand_ = 0;
    bool eqMoved_ = false;
    fx::EqPoint eqStart_;
    juce::uint32 wheelTime_ = 0;  // rolagens seguidas no mesmo ponto são um só passo de desfazer
    int wheelBand_ = -1;
    std::array<fx::BandAjuste, kMaxBands> bands_{};  // tipo, inclinação e ligada de cada banda, lidos do motor
    juce::ComponentDragger dragger_;
    bool dragging_ = false;
    bool pieceGrab_ = false;  // arrasto da peça pelo cabeçalho (card), entregue a onPieceDrag
    bool pieceMoving_ = false;  // o arrasto da peça passou do limiar
};
}  // namespace daw::ui
