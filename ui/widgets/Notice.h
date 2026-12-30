#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw::ui {
// Aviso de ação impossível (design FolhaEdicao): 560 px, triângulo, título, motivo, botão opcional com atalho
// e x. Some sozinho em 6 s. Nada muda no projeto. Molde para todo "não dá para fazer isso".
class Notice : public juce::Component, private juce::Timer {
public:
    static constexpr int kWidth = 560;
    static constexpr int kHeight = 56;

    Notice(juce::String title, juce::String body, juce::String action = {}, juce::String shortcut = {});

    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

    std::function<void()> onAction;
    std::function<void()> onClose;  // x, botão ou fim dos 6 s

private:
    void timerCallback() override;
    juce::Rectangle<float> actionBounds() const;
    juce::Rectangle<float> closeBounds() const;

    juce::String title_;
    juce::String body_;
    juce::String action_;
    juce::String shortcut_;
};
}  // namespace daw::ui
