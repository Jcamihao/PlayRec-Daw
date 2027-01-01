#pragma once

#include "core/InstrumentChoice.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace daw::ui {
// Menu "Instrumento de <faixa>" (mockup MenuInstrumento), sobre uma camada que cobre a janela.
class InstrumentMenu : public juce::Component, private juce::TextEditor::Listener {
public:
    InstrumentMenu(juce::String track, std::vector<PluginDesc> plugins, TrackInstrument current,
                   const juce::String& query = {});

    // anchor: canto superior esquerdo pedido (coordenadas de parent); o painel não sai da tela.
    void showOver(juce::Component& parent, juce::Point<int> anchor);

    std::function<void(const InstrumentChoice&)> onPick;  // source none: tirar o instrumento
    std::function<void()> onOpenWindow;
    std::function<void()> onDismiss;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    enum class Kind { group, item, window, remove };
    struct Row {
        Kind kind;
        juce::String title;
        InstrumentChoice choice;
    };

    void textEditorTextChanged(juce::TextEditor&) override { rebuild(); }
    void textEditorReturnKeyPressed(juce::TextEditor&) override;
    void textEditorEscapeKeyPressed(juce::TextEditor&) override;
    void rebuild();
    void pick(const Row& row);
    int rowAt(juce::Point<int> at) const;  // índice em rows_, ou -1
    juce::Rectangle<int> rowBounds(int index) const;
    juce::Rectangle<int> listBounds() const;
    juce::Rectangle<int> panelBounds() const;
    juce::Rectangle<int> closeBounds() const;
    juce::Rectangle<int> clearBounds() const;  // "Limpar" do estado sem resultado

    juce::String track_;
    std::vector<PluginDesc> plugins_;
    TrackInstrument current_;
    juce::TextEditor search_;
    std::vector<Row> rows_, actions_;  // lista rolável e ações fixas do rodapé
    juce::Point<int> anchor_;
    int hover_ = -1;  // em rows_ e depois actions_
    int scroll_ = 0;
};
}  // namespace daw::ui
