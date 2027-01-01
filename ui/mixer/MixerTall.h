#pragma once

#include <juce_graphics/juce_graphics.h>

namespace daw::ui::mixer {
// Coluna de rótulos da tela cheia (mockup Canais), nas mesmas alturas das linhas dos canais.
void drawTallLabels(juce::Graphics& g, juce::Rectangle<float> area, float effectBoxHeight);
}  // namespace daw::ui::mixer
