#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace daw::ui {
// Menu de contexto do design (FolhaEdicao): 276 px, título, faixa de gravação opcional, itens de 28 px
// (40 px quando há motivo) com o atalho à direita. Molde para todo menu de botão direito.
class ContextMenu : public juce::Component {
public:
    struct Item {
        juce::String label;
        juce::String shortcut;
        juce::String note;
        bool enabled = true;
        bool separated = false;  // 8 px acima
        bool keepOpen = false;   // abre outra camada: o menu fica
        std::function<void()> action;
    };

    static constexpr int kWidth = 276;

    ContextMenu(juce::String title, juce::String banner, std::vector<Item> items);

    // Canto do menu para um ponteiro em `at`, sem sair da área (design: ctxX e ctxY).
    juce::Point<int> placeAt(juce::Point<int> at, juce::Rectangle<int> area) const;

    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

    std::function<void()> onDone;  // fecha o menu (chamado de forma assíncrona)

private:
    juce::Rectangle<float> rowBounds(std::size_t index) const;
    int itemAt(juce::Point<float> at) const;

    juce::String title_;
    juce::String banner_;
    std::vector<Item> items_;
    int hover_ = -1;
};
}  // namespace daw::ui
