#pragma once

#include "ui/theme/ThemeStore.h"
#include "ui/widgets/LevelMeter.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>

// Helpers de desenho do mockup Faixas (medidas em px lógicos, tema espaco; escala de texto 1).
namespace daw::ui::draw {
constexpr float kBarH = 32.0f;       // régua de compassos
constexpr float kOverviewH = 18.0f;  // visão geral do projeto (topo)
constexpr float kTopH = 50.0f;      // topo: visão geral + régua
constexpr float kMasterH = 40.0f;   // linha do Master (rodapé)
constexpr float kTimeH = 20.0f;     // régua de tempo (minutos:segundos), abaixo do Master
constexpr float kHeaderDefaultW = 355.0f;  // cabeçalho das faixas: padrão (design Faixas)
constexpr float kHeaderMinW = 250.0f;       // menor: cabeçalho estreito (design, cab 250)
constexpr float kHeaderMaxW = 480.0f;       // maior que isto desperdiça a área de clipes
constexpr float kLinha = 105.0f;     // linha normal (design Faixas: linha 105)
constexpr float kLinhaGrupo = 105.0f; // linha quando há grupo na tela
constexpr float kBlockDefault = 110.0f;  // bloco de cor do cabeçalho: padrão
constexpr float kBlockNarrow = 92.0f;    // estreito (cab < 300)
constexpr float kBlockWide = 150.0f;     // largo (cab >= 420)
constexpr float kRecolhida = 32.0f;  // faixa recolhida
constexpr float kColourW = 34.0f;
constexpr float kBeatsPerBar = 4.0f;
constexpr float kSpine = 24.0f;      // recuo das faixas dentro do grupo
constexpr float kExpandida = 184.0f; // faixa expandida (no mínimo)

inline const juce::String kMinus = juce::String::fromUTF8("\xe2\x88\x92");
inline const juce::String kInfinity = juce::String::fromUTF8("\xe2\x88\x9e");
inline const juce::String kEllipsis = juce::String::fromUTF8("\xe2\x80\xa6");

inline juce::String fitEllipsis(const juce::String& text, const juce::Font& font, float maxWidth)
{
    if (font.getStringWidthFloat(text) <= maxWidth) {
        return text;
    }
    juce::String shown = text;
    while (shown.isNotEmpty() && font.getStringWidthFloat(shown + kEllipsis) > maxWidth) {
        shown = shown.dropLastCharacters(1);
    }
    return shown + kEllipsis;
}

inline void drawText(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, const juce::Font& font,
                     juce::Colour colour, juce::Justification justification)
{
    g.setFont(font);
    g.setColour(colour);
    g.drawText(fitEllipsis(text, font, area.getWidth()), area, justification, false);
}

// Número no formato do design: vírgula decimal, "−" e "−∞" para silêncio.
inline juce::String dbLabel(double db, bool plusSign = false)
{
    if (std::isinf(db) || db <= -100.0) {
        return kMinus + kInfinity;
    }
    const double rounded = std::round(db * 10.0) / 10.0;
    juce::String text = juce::String(std::fabs(rounded), 1).replace(".", ",");
    if (rounded < 0.0) {
        return kMinus + text;
    }
    return (plusSign && rounded > 0.0 ? juce::String{"+"} : juce::String{}) + text;
}

inline std::string hexOf(juce::Colour colour)
{
    return "#" + colour.toDisplayString(false).toStdString();
}

// SVG do mockup (conteúdo de <path>) numa caixa; currentColor vira a cor dada. O retângulo invisível
// do tamanho do viewBox impede o JUCE de esticar o desenho até a caixa; o resultado fica em cache.
inline void drawSvg(juce::Graphics& g, juce::Rectangle<float> box, float viewW, float viewH, const std::string& root,
                    const std::string& inner, juce::Colour colour)
{
    static std::map<std::string, std::unique_ptr<juce::Drawable>> cache;
    std::string body = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 " + std::to_string(viewW) + " " +
                       std::to_string(viewH) + "\"><rect x=\"0\" y=\"0\" width=\"" + std::to_string(viewW) + "\" height=\"" +
                       std::to_string(viewH) + "\" fill=\"none\"/><g " + root + ">" + inner + "</g></svg>";
    const auto hex = hexOf(colour);
    for (auto at = body.find("currentColor"); at != std::string::npos; at = body.find("currentColor", at)) {
        body.replace(at, 12, hex);
    }
    auto& drawable = cache[body];
    if (drawable == nullptr) {
        if (const auto xml = juce::XmlDocument::parse(juce::String{body})) {
            drawable = juce::Drawable::createFromSVG(*xml);
        }
    }
    if (drawable != nullptr) {
        drawable->drawWithin(g, box, juce::RectanglePlacement::stretchToFit, 1.0f);
    }
}

// Botão .tecla do mockup: contorno de 1 px; apertado ganha a lâmpada de 3 px na base.
inline void drawKey(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour fill, bool pressed = false,
                    float radius = 3.0f)
{
    g.setColour(fill);
    g.fillRoundedRectangle(area, radius);
    if (pressed) {
        juce::Path clip;
        clip.addRoundedRectangle(area, radius);
        g.saveState();
        g.reduceClipRegion(clip);
        g.setColour(token("lampada"));
        g.fillRect(area.withTop(area.getBottom() - 3.0f));
        g.restoreState();
    } else {
        g.setColour(token("controle-ativo"));
        g.drawRoundedRectangle(area.reduced(0.5f), radius, 1.0f);
    }
}

inline const char* kStroke = "fill=\"none\" stroke=\"currentColor\" stroke-linecap=\"round\" stroke-linejoin=\"round\"";

inline std::string strokeWidth(float width)
{
    return " stroke-width=\"" + juce::String(width, 2).toStdString() + "\"";
}

inline juce::Colour hexColour(const std::string& hex)
{
    const auto part = [&hex](std::size_t at) { return static_cast<juce::uint8>(std::stoi(hex.substr(at, 2), nullptr, 16)); };
    return juce::Colour{part(1), part(3), part(5)};
}

inline double relativeLuminance(juce::Colour colour)
{
    const auto linear = [](double value) { return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4); };
    return 0.2126 * linear(colour.getFloatRed()) + 0.7152 * linear(colour.getFloatGreen()) +
           0.0722 * linear(colour.getFloatBlue());
}

// Curva cúbica de Bézier (CSS cubic-bezier) para as animações do estilo.json.
inline double bezierEase(double t, double x1, double y1, double x2, double y2)
{
    if (t <= 0.0) {
        return 0.0;
    }
    if (t >= 1.0) {
        return 1.0;
    }
    const auto bx = [&](double s) { return 3.0 * (1.0 - s) * (1.0 - s) * s * x1 + 3.0 * (1.0 - s) * s * s * x2 + s * s * s; };
    const auto by = [&](double s) { return 3.0 * (1.0 - s) * (1.0 - s) * s * y1 + 3.0 * (1.0 - s) * s * s * y2 + s * s * s; };
    double lo = 0.0;
    double hi = 1.0;
    for (int i = 0; i < 40; ++i) {
        const double mid = (lo + hi) / 2.0;
        if (bx(mid) < t) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return by((lo + hi) / 2.0);
}
}  // namespace daw::ui::draw
