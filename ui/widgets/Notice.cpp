#include "ui/widgets/Notice.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

namespace daw::ui {
namespace {
constexpr int kLifeMs = 6000;
constexpr float kBodyLine = 17.0f;  // altura de cada linha do motivo (design FolhaEdicao)
constexpr float kBodyLeft = 16.0f + 18.0f + 12.0f;

void draw(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, const juce::Font& font, juce::Colour colour)
{
    g.setColour(colour);
    g.setFont(font);
    g.drawText(text, area, juce::Justification::centredLeft, true);
}
}  // namespace

Notice::Notice(juce::String title, juce::String body, juce::String action, juce::String shortcut)
    : title_(std::move(title)), body_(std::move(body)), action_(std::move(action)), shortcut_(std::move(shortcut))
{
    setSize(kWidth, kHeight);  // largura antes de medir: o corpo termina antes do botão ou do x
    bodyLines_ = wrappedLines();
    setSize(kWidth, kHeight + static_cast<int>((bodyLines_ - 1) * kBodyLine));
    setTitle(title_ + ". " + body_);
    startTimer(kLifeMs);
}

juce::Rectangle<float> Notice::closeBounds() const
{
    return {static_cast<float>(getWidth()) - 9.0f - 28.0f, (static_cast<float>(getHeight()) - 28.0f) * 0.5f, 28.0f, 28.0f};
}

float Notice::bodyRight() const
{
    return (action_.isEmpty() ? closeBounds().getX() : actionBounds().getX()) - 12.0f;
}

int Notice::wrappedLines() const
{
    const auto font = fonts::text(13.0f, 400);
    juce::AttributedString text{body_};
    text.setFont(font);
    text.setLineSpacing(std::max(0.0f, kBodyLine - font.getHeight()));
    juce::TextLayout layout;
    layout.createLayout(text, bodyRight() - kBodyLeft);
    return std::max(1, layout.getNumLines());
}

juce::Rectangle<float> Notice::actionBounds() const
{
    if (action_.isEmpty()) {
        return {};
    }
    const float width = 22.0f + fonts::text(13.0f, 600).getStringWidthFloat(action_) + 8.0f
                        + fonts::number(16.0f, 500).getStringWidthFloat(shortcut_);
    return {closeBounds().getX() - 12.0f - width, (static_cast<float>(getHeight()) - 30.0f) * 0.5f, width, 30.0f};
}

void Notice::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("aviso-fundo"));
    g.fillRoundedRectangle(box, 3.0f);
    g.setColour(token("aviso"));
    g.drawRoundedRectangle(box.reduced(0.5f), 3.0f, 1.0f);

    // triângulo de atenção (desenho 14 x 14 do design, em 18 px)
    juce::Path warning;
    warning.startNewSubPath(7.0f, 1.5f);
    warning.lineTo(13.0f, 12.3f);
    warning.lineTo(1.0f, 12.3f);
    warning.closeSubPath();
    warning.startNewSubPath(7.0f, 5.6f);
    warning.lineTo(7.0f, 8.6f);
    warning.startNewSubPath(7.0f, 10.5f);
    warning.lineTo(7.0f, 10.55f);
    g.setColour(token("aviso"));
    g.strokePath(warning, juce::PathStrokeType{1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded},
                 juce::AffineTransform::scale(18.0f / 14.0f).translated(16.0f, box.getCentreY() - 9.0f));

    const float left = kBodyLeft;
    const float right = bodyRight();
    draw(g, title_, {left, 9.0f, right - left, 18.0f}, fonts::text(14.0f, 600), token("texto"));
    if (bodyLines_ > 1) {
        const auto font = fonts::text(13.0f, 400);
        juce::AttributedString text{body_};
        text.setFont(font);
        text.setColour(token("texto"));
        text.setLineSpacing(std::max(0.0f, kBodyLine - font.getHeight()));
        juce::TextLayout layout;
        layout.createLayout(text, right - left);
        layout.draw(g, {left, 30.0f, right - left, kBodyLine * static_cast<float>(bodyLines_)});
    } else {
        draw(g, body_, {left, 30.0f, right - left, 17.0f}, fonts::text(13.0f, 400), token("texto"));
    }

    if (action_.isNotEmpty()) {
        const auto button = actionBounds();
        g.setColour(token("aviso"));
        g.fillRoundedRectangle(button, 2.0f);
        const auto inside = button.reduced(11.0f, 0.0f);
        draw(g, action_, inside, fonts::text(13.0f, 600), token("texto-inverso"));
        g.setFont(fonts::number(16.0f, 500));
        g.drawText(shortcut_, inside, juce::Justification::centredRight, false);
    }
    const auto x = closeBounds().reduced(9.0f);
    g.setColour(token("texto"));
    g.drawLine({x.getTopLeft(), x.getBottomRight()}, 1.6f);
    g.drawLine({x.getTopRight(), x.getBottomLeft()}, 1.6f);
}

void Notice::mouseMove(const juce::MouseEvent& e)
{
    setMouseCursor(closeBounds().contains(e.position) || actionBounds().contains(e.position)
                       ? juce::MouseCursor::PointingHandCursor
                       : juce::MouseCursor::NormalCursor);
}

void Notice::mouseUp(const juce::MouseEvent& e)
{
    const bool act = actionBounds().contains(e.position);
    if (!act && !closeBounds().contains(e.position)) {
        return;
    }
    const auto run = act ? onAction : std::function<void()>{};
    if (onClose) {
        onClose();
    }
    if (run) {
        run();
    }
}

void Notice::timerCallback()
{
    stopTimer();
    if (onClose) {
        onClose();
    }
}
}  // namespace daw::ui
