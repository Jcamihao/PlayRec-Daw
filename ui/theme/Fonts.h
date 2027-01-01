#pragma once

#include <juce_graphics/juce_graphics.h>

namespace daw::ui::fonts {
// Escalas do estilo (estilo.json): texto 1, número 0.8, visor 1.2. Os px são os do mockup.
juce::Font text(float px, int weight = 400);   // IBM Plex Sans: 400, 500, 600 ou 700
juce::Font number(float px, int weight = 500);  // números (escala 0.8)
juce::Font display(float px);                   // visor Doto 900 (escala 1.2)
juce::Font title(float px);                     // Archivo 800, largura 120 (escala 0.9), espaço -0.02em
}  // namespace daw::ui::fonts
