#include "ui/widgets/Disc.h"

#include "ui/theme/ThemeStore.h"

#include <cmath>

namespace daw::ui {
namespace {
constexpr float kRadius[]{90.0f, 71.0f, 52.0f, 33.0f};
constexpr const char* kColour[]{"faixa-1", "faixa-2", "faixa-5", "faixa-1"};
constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

void fill(juce::Graphics& g, const char* data, juce::AffineTransform transform, const char* colour, bool evenOdd)
{
    auto path = juce::Drawable::parseSVGPath(data);
    path.setUsingNonZeroWinding(!evenOdd);
    path.applyTransform(transform);
    g.setColour(token(colour));
    g.fillPath(path);
}
}  // namespace

void paintDisc(juce::Graphics& g, juce::Rectangle<float> area, const std::array<GrooveState, 4>& grooves, float turn)
{
    const float scale = area.getWidth() / 200.0f;
    const auto centre = area.getCentre();
    for (std::size_t i = 0; i < grooves.size(); ++i) {
        const auto& groove = grooves[i];
        const float radius = kRadius[i] * scale;
        const float length = kTwoPi * radius;
        juce::Path circle;
        // 0 rad no JUCE é o topo: igual ao rotate(-90) do mockup.
        const float from = groove.kind == Groove::spin ? turn * kTwoPi : 0.0f;
        circle.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, from, from + kTwoPi, true);
        float width = 12.0f * scale;
        float dashes[2]{};
        switch (groove.kind) {
        case Groove::empty: width = 3.0f * scale; dashes[0] = 3.0f * scale; dashes[1] = 9.0f * scale; break;
        case Groove::full: break;
        case Groove::part: dashes[0] = length * groove.fraction; dashes[1] = length * 2.0f; break;
        case Groove::spin: dashes[0] = length * 0.3f; dashes[1] = length * 0.7f; break;
        case Groove::fail: dashes[0] = dashes[1] = length / 12.0f; break;
        }
        g.setColour(token(groove.kind == Groove::empty  ? "texto-desabilitado"
                          : groove.kind == Groove::fail ? "aviso"
                                                        : kColour[i]));
        const juce::PathStrokeType stroke{width};
        if (dashes[0] > 0.0f) {
            juce::Path dashed;
            stroke.createDashedStroke(dashed, circle, dashes, 2);
            g.fillPath(dashed);
        } else if (groove.kind != Groove::part) {
            g.strokePath(circle, stroke);
        }
    }
    fill(g, "M100 82a18 18 0 1 0 0 36a18 18 0 1 0 0-36M100 94.5a5.5 5.5 0 1 1 0 11a5.5 5.5 0 1 1 0-11",
         juce::AffineTransform::scale(scale).translated(area.getX(), area.getY()), "gravacao", true);
}

void paintMark(juce::Graphics& g, juce::Rectangle<float> area)
{
    const auto at = juce::AffineTransform::scale(area.getWidth() / 64.0f).translated(area.getX(), area.getY());
    fill(g, "M2 6h8v52H2z", at, "faixa-1", false);
    fill(g, "M13 58h8L32 6h-8z", at, "faixa-2", false);
    fill(g, "M30 41a17 17 0 1 0 34 0a17 17 0 1 0 -34 0zM39.8 41a7.2 7.2 0 1 0 14.4 0a7.2 7.2 0 1 0 -14.4 0z", at,
         "faixa-1", true);
    fill(g, "M39.8 41a7.2 7.2 0 1 0 14.4 0a7.2 7.2 0 1 0 -14.4 0zM45 41a2 2 0 1 0 4 0a2 2 0 1 0 -4 0z", at,
         "gravacao", true);
}
}  // namespace daw::ui
