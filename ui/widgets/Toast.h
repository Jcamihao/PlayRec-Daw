#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw::ui {
// Aviso curto embaixo da tela (560 px), com um botão opcional; some sozinho em 6 s.
class Toast : public juce::Component, private juce::Timer {
public:
    static constexpr int kWidth = 560;
    static constexpr int kHeight = 56;

    void show(const juce::String& title, const juce::String& detail, const juce::String& button,
              const juce::String& shortcut, bool alert);
    void dismiss();

    std::function<void()> onAction;

    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    void timerCallback() override { dismiss(); }
    juce::Rectangle<float> buttonArea() const;
    juce::Rectangle<float> closeArea() const;

    juce::String title_, detail_, button_, shortcut_;
    bool alert_ = false;
};
}  // namespace daw::ui
