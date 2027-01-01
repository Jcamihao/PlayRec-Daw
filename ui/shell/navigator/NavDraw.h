#pragma once

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <juce_gui_basics/juce_gui_basics.h>

// Desenho comum do navegador. Os caminhos são os do mockup Navegador (tabela IC), numa caixa 24x24.
namespace daw::ui::nav {
struct Glyph {
    const char* stroke;
    const char* fill;
};

namespace glyph {
inline constexpr Glyph all{"M3.5 3.5h7v7h-7zM13.5 3.5h7v7h-7zM3.5 13.5h7v7h-7zM13.5 13.5h7v7h-7z", ""};
inline constexpr Glyph plug{"M9 2.5V8M15 2.5V8M5.5 8h13v4a6.5 6.5 0 0 1-13 0zM12 18.5V22", ""};
inline constexpr Glyph instrument{"M2 6h20v12H2zM7 13v5M12 13v5M17 13v5",
    "M5.7 6h2.6v7H5.7zM10.7 6h2.6v7h-2.6zM15.7 6h2.6v7h-2.6z"};
inline constexpr Glyph timbre{"M1.5 8h5v8h-5zM9.5 8h5v8h-5zM17.5 8h5v8h-5zM6.5 12h3M14.5 12h3", ""};
inline constexpr Glyph effect{"M2 12h4.5l3-7.5 4.5 15 3-7.5H22", ""};
inline constexpr Glyph sample{"M3 11v2M7.5 7.5v9M12 3.5v17M16.5 7.5v9M21 11v2", ""};
inline constexpr Glyph clip{"M3 5.5h18v13H3zM7 10h4.5M12.5 14h4.5", ""};
inline constexpr Glyph project{"M5 2.5h9.5L19.5 7.5v14H5zM14 2.5V8h5.5", ""};
inline constexpr Glyph folder{"M2.5 5h7l2 3h10v11.5h-19z", ""};
inline constexpr Glyph missing{"M12 3 22 20.5H2zM12 10v4.5M12 17.5v0.1", ""};
inline constexpr Glyph drum{"M2 4.5h20v15H2zM5.5 15.5h2M9.5 15.5h2M13.5 15.5h2M17.5 15.5h1.5",
    "M5 8h2.5v3H5zM9 8h2.5v3H9zM13 8h2.5v3H13zM17 8h2v3h-2z"};
inline constexpr Glyph organ{"M3 15V9.5a1.6 1.6 0 0 1 3.2 0V15M7.6 15V5.5a1.6 1.6 0 0 1 3.2 0V15M13.2 15V5.5a1.6 1.6 0 0 1 3.2 0V15M17.8 15V9.5a1.6 1.6 0 0 1 3.2 0V15M2 15h20v6H2zM7 18v3M12 18v3M17 18v3",
    "M3.9 12h1.4v1.3H3.9zM8.5 12h1.4v1.3H8.5zM14.1 12h1.4v1.3h-1.4zM18.7 12h1.4v1.3h-1.4z"};
inline constexpr Glyph piano{"M3 20V9.5C3 6 5 4 8 4c4.5 0 4 4 6.5 6S21 11 21 15v5zM3 15.5h18M7.5 15.5V20M12 15.5V20M16.5 15.5V20", ""};
inline constexpr Glyph synth{"M2 4.5h20v15H2zM2 12h20M7 12v7.5M12 12v7.5M17 12v7.5",
    "M4.5 8.3a1.3 1.3 0 1 0 2.6 0a1.3 1.3 0 1 0 -2.6 0zM8.7 8.3a1.3 1.3 0 1 0 2.6 0a1.3 1.3 0 1 0 -2.6 0zM13.5 6.8h6v3h-6z"};
inline constexpr Glyph pads{"M3 3h18v18H3z",
    "M5.8 5.8h3.4v3.4H5.8zM10.3 10.3h3.4v3.4h-3.4zM14.8 5.8h3.4v3.4h-3.4zM5.8 14.8h3.4v3.4H5.8zM14.8 14.8h3.4v3.4h-3.4z"};
inline constexpr Glyph amp{"M2.5 4.5h19v15h-19zM2.5 9.5h19M6 13h12M6 16h12M5 19.5v2M19 19.5v2",
    "M5 7a1 1 0 1 0 2 0a1 1 0 1 0 -2 0zM8.5 7a1 1 0 1 0 2 0a1 1 0 1 0 -2 0zM12 7a1 1 0 1 0 2 0a1 1 0 1 0 -2 0z"};
inline constexpr Glyph pedal{"M5.5 2h13v20h-13zM5.5 11.5h13M9.7 16.7a2.3 2.3 0 1 0 4.6 0a2.3 2.3 0 1 0 -4.6 0z",
    "M7.8 6.3a1.5 1.5 0 1 0 3 0a1.5 1.5 0 1 0 -3 0zM13.2 6.3a1.5 1.5 0 1 0 3 0a1.5 1.5 0 1 0 -3 0z"};
inline constexpr Glyph star16{"", "M8 1.5 10 6l4.8.5-3.6 3.2 1 4.8L8 12l-4.2 2.5 1-4.8L1.2 6.5 6 6z"};
inline constexpr Glyph speaker16{"M2 6v4h2.5L8 13V3L4.5 6zM10.5 5.5a3.5 3.5 0 0 1 0 5", ""};
inline constexpr Glyph metronome16{"M5.5 2h4l2.5 12H3zM3.8 10.5h7.5M7.5 10.5 13 4", ""};
inline constexpr Glyph scan16{"M13.5 8A5.5 5.5 0 1 1 11.7 4M13.5 2v3h-3", ""};
}  // namespace glyph

// box: lado do viewBox do caminho (24 nos ícones, 16 nos glifos com sufixo 16).
inline void draw(juce::Graphics& g, Glyph icon, juce::Rectangle<float> area, juce::Colour colour, float stroke = 1.7f,
                 float box = 24.0f)
{
    const float scale = area.getWidth() / box;
    const auto place = juce::AffineTransform::scale(scale).translated(area.getX(), area.getY());
    g.setColour(colour);
    if (*icon.stroke != 0) {
        auto path = juce::Drawable::parseSVGPath(icon.stroke);
        path.applyTransform(place);
        g.strokePath(path, juce::PathStrokeType{stroke * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
    }
    if (*icon.fill != 0) {
        auto path = juce::Drawable::parseSVGPath(icon.fill);
        path.applyTransform(place);
        g.fillPath(path);
    }
}

inline void box(juce::Graphics& g, juce::Rectangle<float> area, const char* colour, float radius = 2.0f)
{
    g.setColour(token(colour));
    g.fillRoundedRectangle(area, radius);
}

inline void text(juce::Graphics& g, const juce::String& value, juce::Rectangle<int> area, float px, int weight,
                 juce::Colour colour, juce::Justification justification = juce::Justification::centredLeft)
{
    g.setColour(colour);
    g.setFont(fonts::text(px, weight));
    g.drawText(value, area, justification, true);
}

inline int textWidth(const juce::String& value, float px, int weight)
{
    return juce::roundToInt(std::ceil(juce::GlyphArrangement::getStringWidth(fonts::text(px, weight), value)));
}

// Texto em várias linhas (line-height do CSS); devolve a altura usada. g nulo: só mede.
inline int paragraph(juce::Graphics* g, const juce::String& value, juce::Rectangle<int> area, float px, juce::Colour colour,
                     juce::Justification justification = juce::Justification::topLeft, float lineHeight = 1.45f)
{
    const auto font = fonts::text(px, 400);
    juce::AttributedString string;
    string.setJustification(justification);
    string.setLineSpacing(px * lineHeight - font.getHeight());
    string.append(value, font, colour);
    juce::TextLayout layout;
    layout.createLayout(string, static_cast<float>(area.getWidth()));
    if (g != nullptr) {
        layout.draw(*g, area.toFloat());
    }
    return juce::roundToInt(static_cast<float>(layout.getNumLines()) * px * lineHeight);
}
}  // namespace daw::ui::nav
