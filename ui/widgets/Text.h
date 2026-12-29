#pragma once

#include <juce_graphics/juce_graphics.h>

namespace daw::ui {
// Texto com quebra de linha dentro de uma largura. Devolve a altura usada.
float drawWrapped(juce::Graphics& g, const juce::String& text, const juce::Font& font, juce::Colour colour,
                  juce::Rectangle<float> area, float lineSpacing = 1.5f);
}  // namespace daw::ui
