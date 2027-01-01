#pragma once

#include "ui/theme/ThemeStore.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw::ui {
// Contorno tracejado de quem recebe o que está sendo arrastado (design: 2 px, cor de seleção).
inline void paintDropOutline(juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::Path frame;
    frame.addRoundedRectangle(area.reduced(1.0f), 4.0f);
    juce::Path dashed;
    const float dashes[] = {5.0f, 4.0f};
    juce::PathStrokeType{2.0f}.createDashedStroke(dashed, frame, dashes, 2);
    g.setColour(token("selecao"));
    g.fillPath(dashed);
}
}  // namespace daw::ui
