#include "ui/stems/StemsBar.h"

#include "ui/theme/ThemeStore.h"

namespace daw::ui {
StemsBar::StemsBar(Backend& backend) : backend_(backend), action_{"Cancelar"}
{
    text_.setFont(juce::Font{13.0f});
    addAndMakeVisible(text_);
    action_.onClick = [this] { act(); };
    addAndMakeVisible(action_);
    setVisible(false);
    startTimerHz(4);
}

StemsBar::~StemsBar()
{
    stopTimer();
}

void StemsBar::act()
{
    if (shown_ == StemState::running) {
        const auto cancelled = backend_.stems().cancel();
        text_.setText(cancelled.ok() ? "cancelando..." : juce::String::fromUTF8(cancelled.error().message.c_str()),
                      juce::dontSendNotification);
        return;
    }
    dismissed_ = true;
    setVisible(false);
}

void StemsBar::timerCallback()
{
    const auto status = backend_.stems().status();
    if (status.state == StemState::running) {
        dismissed_ = false;
    }
    const bool show = !dismissed_ && status.state != StemState::idle;
    if (!show) {
        setVisible(false);
        shown_ = status.state;
        return;
    }
    juce::String message;
    juce::String button = "Fechar";
    switch (status.state) {
    case StemState::running:
        message = "Separando stems " + juce::String{static_cast<int>(status.progress * 100.0)} + "%  "
                  + juce::String::fromUTF8(status.message.c_str());
        button = "Cancelar";
        break;
    case StemState::done: message = "Stems prontos (grupo criado)"; break;
    case StemState::failed: message = "Erro: " + juce::String::fromUTF8(status.message.c_str()); break;
    case StemState::cancelled: message = "Separação cancelada"; break;
    case StemState::idle: break;
    }
    text_.setText(message, juce::dontSendNotification);
    action_.setButtonText(button);
    progress_ = status.progress;
    shown_ = status.state;
    setVisible(true);
    repaint();
}

void StemsBar::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 5.0f);
    g.setColour(token("controle"));
    g.drawRoundedRectangle(box.reduced(0.5f), 5.0f, 1.0f);
    if (shown_ == StemState::running) {
        g.setColour(token("destaque"));
        auto strip = box;
        g.fillRoundedRectangle(strip.removeFromBottom(3.0f).withWidth(box.getWidth() * static_cast<float>(progress_)), 1.5f);
    }
}

void StemsBar::resized()
{
    auto area = getLocalBounds().reduced(10, 6);
    action_.setBounds(area.removeFromRight(96));
    area.removeFromRight(8);
    text_.setBounds(area);
}
}  // namespace daw::ui
