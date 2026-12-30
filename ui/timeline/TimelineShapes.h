#pragma once

#include <juce_graphics/juce_graphics.h>

namespace daw::ui {
// Formas de onda e de notas do mockup (Faixas.dc.html, renderVals: wave/midi). Geradas com a mesma
// semente e a mesma sequência do design; ficam em unidades (x: 0..largura, y: 0..100).
enum class ShapeKind { drum, voice, tone, bass, keys, pad };

struct ShapePath {
    juce::Path path;
    float width = 1.0f;  // largura da caixa em unidades (altura é sempre 100)
};

ShapePath waveShape(ShapeKind kind, double bars, int seed);
ShapePath midiShape(ShapeKind kind, double bars);
}  // namespace daw::ui
