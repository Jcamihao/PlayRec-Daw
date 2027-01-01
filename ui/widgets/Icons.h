#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw::ui {
// Ícones do mockup (SVG), desenhados na cor pedida.
enum class Icon {
    nav, bottomPanel, sidePanel, metronome, follow, play, stop, rec, loop,
    nudgeBack, nudgeForward, scale, plus, automation, backToAuto, capture, sessionRec, punchIn, punchOut,
    pen, keyboard, session, timeline, chevron, check, warning, error,
    close, minimise, maximise,
    search, collapse, expand, star, starLine, all, plug, instrument, effect, timbre, sample, clip, file
};

void drawIcon(juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour);
}  // namespace daw::ui
