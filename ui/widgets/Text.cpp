#include "ui/widgets/Text.h"

namespace daw::ui {
float drawWrapped(juce::Graphics& g, const juce::String& text, const juce::Font& font, juce::Colour colour,
                  juce::Rectangle<float> area, float lineSpacing)
{
    juce::AttributedString attributed;
    attributed.setJustification(juce::Justification::topLeft);
    // Como line-height do CSS: múltiplo do corpo (em), não da altura da fonte no JUCE.
    attributed.setLineSpacing(font.getHeightInPoints() * lineSpacing - font.getHeight());
    attributed.append(text, font, colour);
    juce::TextLayout layout;
    layout.createLayout(attributed, area.getWidth());
    layout.draw(g, area);
    return layout.getHeight();
}
}  // namespace daw::ui
