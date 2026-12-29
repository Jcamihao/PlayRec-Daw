#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw::ui {
// Ícones do mockup (SVG), desenhados na cor pedida.
enum class Icon {
    nav, bottomPanel, sidePanel, metronome, countIn, quantise, follow, play, stop, rec, loop,
    undo, redo, pen, keyboard, session, timeline, exportWav, chevron, check, warning, error,
    close, minimise, maximise,
    search, collapse, expand, star, all, plug, instrument, effect, sample, clip, file
};

void drawIcon(juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour);
}  // namespace daw::ui
