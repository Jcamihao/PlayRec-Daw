#pragma once

#include "ui/timeline/TimelineDraw.h"

namespace daw::ui {
// Duas setas do "Trocar instrumento" no cabeçalho da peça.
inline void drawSwapIcon(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour ink)
{
    draw::drawSvg(g, area.withSizeKeepingCentre(13.0f, 13.0f), 14.0f, 14.0f, draw::kStroke + draw::strokeWidth(1.6f),
                  "<path d=\"M2 4.5h9M8.5 2 11 4.5 8.5 7M12 9.5H3M5.5 7 3 9.5 5.5 12\"/>", ink);
}
}  // namespace daw::ui
