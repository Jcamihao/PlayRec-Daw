#pragma once

#include "ui/fx/FxModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstddef>
#include <functional>
#include <vector>

namespace daw::ui {
// Faders verticais do EQ gráfico: uma coluna por banda, de -12 a +12 dB.
// Arrastar muda o ganho; duplo clique volta a 0 dB; setas sobem e descem 0,5 dB; Shift = fino.
class FxBands : public juce::Component {
public:
    explicit FxBands(std::size_t count);  // uma coluna por banda; o número da banda fica em cima

    void setValue(int band, double db);  // vindo do projeto
    void setOn(bool on);                 // efeito desligado: textos e preenchimento apagados

    // continuing = mesmo gesto (arrasto): um passo só de desfazer.
    std::function<void(int band, double db, bool continuing)> onSet;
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
    int bandAt(juce::Point<float> p) const;
    juce::Rectangle<float> cellOf(int band) const;
    float trackTop() const;  // abaixo do número da banda
    float trackBottom() const;
    float yOf(double db) const;
    void change(int band, double db, bool continuing);

    std::vector<double> values_;
    bool on_ = true;
    int band_ = -1;  // banda do arrasto em curso
    int focus_ = 0;  // banda das setas
    bool moved_ = false;
    double startDb_ = 0.0;
};
}  // namespace daw::ui
