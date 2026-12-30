#pragma once

#include "ui/fx/FxGlue.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace daw::ui {
// Janela do Amp NAM (900x480, AmpNam.dc.html): lista de modelos à esquerda, modelo, desenhos e botões à direita.
class AmpWindow : public FxGlue {
public:
    static constexpr int kWidth = 900;
    static constexpr int kHeight = 480;

    AmpWindow(Backend& backend, Id effect, const fx::Spec& spec);
    ~AmpWindow() override;

    int preferredWidth() const override { return kWidth; }
    int preferredHeight() const override { return kHeight; }

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    class List;

    void readExtra() override;  // a lista marca o modelo atual
    void timerCallback() override;
    void reloadList();
    void toggleGate();
    void fillList();
    void paintModel(juce::Graphics& g) const;
    void paintLoading(juce::Graphics& g) const;

    juce::TextEditor search_;
    juce::Viewport view_;
    std::unique_ptr<List> list_;
    juce::Array<juce::File> library_;  // arquivos da pasta de modelos, na ordem da lista
    juce::ComponentDragger dragger_;
    bool dragging_ = false;
    int ticks_ = 0;
    double gateBefore_ = -50.0;
    std::string listed_;  // modelo e estado desenhados na lista
};
}  // namespace daw::ui
