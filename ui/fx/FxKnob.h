#pragma once

#include "ui/fx/FxModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace daw::ui {
// Célula de um controle: faixa com o nome, botão giratório e número (clique no número para digitar).
// Arrastar para cima ou para baixo; Shift = fino; setas; duplo clique = padrão.
class FxKnob : public juce::Component {
public:
    FxKnob(const fx::Control& control, bool large);

    void setValue(double shown);  // vindo do projeto
    double value() const { return value_; }
    void setOn(bool on);          // efeito desligado: textos apagados

    // continuing = mesmo gesto (arrasto): um passo só de desfazer.
    std::function<void(double shown, bool continuing)> onSet;
    std::function<void()> onGestureEnd;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }

private:
    juce::Rectangle<float> valueArea() const;
    void change(double shown, bool continuing);
    void edit();
    void commit(bool accept);

    const fx::Control& control_;
    bool large_;
    bool on_ = true;
    bool dragging_ = false;
    bool moved_ = false;
    double value_ = 0.0;
    double startNorm_ = 0.0;
    std::unique_ptr<juce::TextEditor> editor_;
};
}  // namespace daw::ui
