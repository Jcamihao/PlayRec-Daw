#pragma once

#include "core/Effect.h"
#include "core/Id.h"
#include "core/Status.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// Lista de efeitos de um canal (mockup OrdemJanela), sobre uma camada que cobre a tela: ponto liga/desliga,
// clique no nome abre a janela, arrasto muda a ordem (um passo de desfazer). Clique fora ou Esc fecha.
class EffectsPopup : public juce::Component {
public:
    EffectsPopup(Backend& backend, Id track, juce::String title);

    // Painel acima de anchor (coordenadas de parent); sem espaço acima, abaixo.
    void showOver(juce::Component& parent, juce::Rectangle<int> anchor);

    std::function<void(const daw::Status&)> onStatus;
    std::function<void()> onChanged;
    std::function<void(Id effect)> onOpen;
    std::function<void()> onAdd;    // "Inserir efeito"
    std::function<void()> onChain;  // "Ver na cadeia de plugins"
    std::function<void()> onDismiss;

    juce::Rectangle<int> panelBounds() const;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void reload();
    juce::Rectangle<int> rowBounds(int index) const;  // efeitos; depois "Inserir" (n) e "Ver na cadeia" (n + 1)
    int rowAt(juce::Point<int> point) const;

    Backend& backend_;
    Id track_;
    juce::String title_;
    std::vector<EffectInfo> effects_;
    juce::Rectangle<int> anchor_;
    juce::Point<int> pointer_;
    int pressed_ = -1;
    bool dragging_ = false;
};
}  // namespace daw::ui
