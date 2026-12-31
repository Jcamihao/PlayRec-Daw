#pragma once

#include "core/ports/IPreview.h"
#include "ui/shell/navigator/NavDraw.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace daw::ui::nav {
// Pré-escuta no rodapé: tocar, onda, volume e "Andamento".
class Footer : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    static constexpr int kHeight = 89;

    Footer();
    void setPreview(IPreview& preview) { preview_ = &preview; }
    // Escolhe o arquivo da escuta; play: já toca.
    void setFile(const juce::File& file, bool play);
    void setWide(bool wide);  // navegador com 360 px ou mais: o botão diz "Andamento"
    void stop();

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;

private:
    void timerCallback() override;
    void toggle();
    juce::Rectangle<int> playArea() const { return {10, 11, 34, 34}; }
    juce::Rectangle<int> waveArea() const { return {52, 11, getWidth() - 62, 34}; }
    juce::Rectangle<int> followArea() const;
    juce::Rectangle<int> sliderArea() const;
    void setVolumeAt(int x);

    IPreview* preview_ = nullptr;
    juce::File file_;
    std::vector<float> peaks_;
    bool wide_ = false;
};
}  // namespace daw::ui::nav
