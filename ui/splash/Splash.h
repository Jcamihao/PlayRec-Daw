#pragma once

#include "ui/splash/SplashModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <string>

namespace daw::ui {
// Tela de inicialização (mockup Abertura): janela sem moldura, sem botão e sem Esc.
class Splash : public juce::Component, private juce::Timer {
public:
    explicit Splash(std::string projectName);

    void showOnDesktop();  // no centro do monitor principal, já desenhada
    void setStage(splash::Stage stage);
    void setNoAudio();
    // A janela principal está desenhada atrás: sai sozinha quando as regras deixam e chama done.
    void finish(std::function<bool()> asking, std::function<void()> done);

    void paint(juce::Graphics& g) override;

private:
    void timerCallback() override;
    void paintNow();

    std::string projectName_;
    splash::Stage stage_ = splash::Stage::audio;
    bool noAudio_ = false;
    bool ready_ = false;
    juce::uint32 shownAt_ = 0;
    juce::uint32 fadeAt_ = 0;
    float turn_ = 0.0f;
    std::function<bool()> asking_;
    std::function<void()> done_;
};
}  // namespace daw::ui
