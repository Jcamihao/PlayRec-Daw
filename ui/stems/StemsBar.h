#pragma once

#include "engine/Backend.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw::ui {
// Barra de progresso da separação (canto da timeline). Mostra andamento, cancela e fecha o resultado.
class StemsBar : public juce::Component, private juce::Timer {
public:
    static constexpr int kWidth = 380;
    static constexpr int kHeight = 44;

    explicit StemsBar(Backend& backend);
    ~StemsBar() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void act();

    Backend& backend_;
    juce::Label text_;
    juce::TextButton action_;
    StemState shown_ = StemState::idle;
    bool dismissed_ = false;
    double progress_ = 0.0;
};
}  // namespace daw::ui
