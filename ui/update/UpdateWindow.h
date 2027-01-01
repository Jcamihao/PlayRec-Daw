#pragma once

#include "ui/update/UpdateModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace daw::ui {
// Janela de atualização (mockup Atualizacao): só desenha uma Screen e devolve o texto do botão clicado.
class UpdateWindow : public juce::Component, private juce::Timer {
public:
    static constexpr int kWidth = 620;
    static constexpr int kHeight = 600;

    UpdateWindow();
    ~UpdateWindow() override;

    void show(const std::string& installed, update_window::Screen screen);

    std::function<void(const std::string&)> onPress;
    std::function<void()> onClose;  // X ou Esc

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    class Button;
    class Notes;

    void timerCallback() override;

    std::string installed_;
    update_window::Screen screen_;
    std::unique_ptr<Button> close_;
    std::vector<std::unique_ptr<Button>> buttons_;
    juce::Viewport viewport_;
    std::unique_ptr<Notes> notes_;
    juce::Rectangle<int> notesHead_;
    float turn_ = 0.0f;
};
}  // namespace daw::ui
