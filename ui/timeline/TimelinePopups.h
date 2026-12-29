#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace daw::ui {
// Menu do mockup (painel de 262 px, itens de 32 px com atalho à direita).
class MenuPanel : public juce::Component {
public:
    struct Item {
        juce::String label;
        juce::String note;
        bool enabled = true;
        std::function<void()> action;
    };

    MenuPanel(std::vector<Item> items, float width = 262.0f);
    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

    std::function<void()> onDone;  // fecha o menu depois de uma escolha

private:
    int itemAt(juce::Point<float> at) const;
    std::vector<Item> items_;
    int hover_ = -1;
    float width_;
};

// Seletor de cor do mockup: paleta do tema (paleta-1 a paleta-24), padrão e, nos clipes, voltar à cor da faixa.
class ColourPicker : public juce::Component {
public:
    ColourPicker(juce::String title, std::optional<juce::Colour> current, bool clip, juce::String note,
                 std::function<void(std::optional<juce::Colour>)> onPick);
    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;

    static constexpr int kWidth = 300;
    std::function<void()> onDone;

private:
    juce::Rectangle<float> swatch(int index) const;
    juce::Rectangle<float> backButton() const;
    juce::String title_;
    std::optional<juce::Colour> current_;
    bool clip_;
    juce::String note_;
    std::function<void(std::optional<juce::Colour>)> onPick_;
};
}  // namespace daw::ui
