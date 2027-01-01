#pragma once

#include "core/Effect.h"
#include "core/Id.h"
#include "core/Instrument.h"
#include "core/Status.h"
#include "ui/fx/FxModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// Põe o efeito na faixa já com os padrões do design, num só passo de desfazer.
daw::Status addEffectWithDefaults(Backend& backend, Id track, EffectKind kind);

// Menu "Adicionar efeito" da cadeia: os efeitos nativos com tela, por nome, sobre uma camada que cobre a janela.
// Clique fora ou Esc fecha sem escolher; clique num nome devolve o tipo para quem chamou.
class AddMenu : public juce::Component {
public:
    // instruments: a faixa é MIDI e ainda não tem instrumento, então o Drum rack e o Sampler SFZ entram na lista.
    explicit AddMenu(bool instruments = false);

    // Mostra a lista com o canto superior esquerdo em anchor (coordenadas de parent).
    void showOver(juce::Component& parent, juce::Point<int> anchor);

    std::function<void(EffectKind)> onPick;
    std::function<void(InstrumentKind)> onPickInstrument;
    std::function<void()> onDismiss;

    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    struct Row {
        EffectKind kind;
        juce::String title;
        juce::String category;
        std::optional<InstrumentKind> instrument = std::nullopt;  // preenchido: a linha é um instrumento
    };

    juce::Rectangle<int> panelBounds() const;
    juce::Rectangle<int> rowBounds(int index) const;
    int rowAt(juce::Point<int> point) const;

    std::vector<Row> rows_;
    juce::Point<int> anchor_;
    int hover_ = -1;
};
}  // namespace daw::ui
