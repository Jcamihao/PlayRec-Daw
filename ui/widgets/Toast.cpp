#include "ui/widgets/Toast.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

namespace daw::ui {
void Toast::show(const juce::String& title, const juce::String& detail, const juce::String& button,
                 const juce::String& shortcut, bool alert)
{
    title_ = title;
    detail_ = detail;
    button_ = button;
    shortcut_ = shortcut;
    alert_ = alert;
    setVisible(true);
    toFront(false);
    repaint();
    startTimer(6000);
}

void Toast::dismiss()
{
    stopTimer();
    setVisible(false);
}

juce::Rectangle<float> Toast::closeArea() const
{
    return {static_cast<float>(getWidth()) - 37.0f, static_cast<float>(getHeight()) * 0.5f - 14.0f, 28.0f, 28.0f};
}

juce::Rectangle<float> Toast::buttonArea() const
{
    if (button_.isEmpty()) {
        return {};
    }
    const float key = shortcut_.isEmpty() ? 0.0f : 8.0f + fonts::number(16.0f).getStringWidthFloat(shortcut_);
    const float width = 22.0f + fonts::text(13.0f, 600).getStringWidthFloat(button_) + key;
    return {closeArea().getX() - 12.0f - width, static_cast<float>(getHeight()) * 0.5f - 15.0f, width, 30.0f};
}

void Toast::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(token(alert_ ? "aviso-fundo" : "superficie-2"));
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(token(alert_ ? "aviso" : "controle-ativo"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 3.0f, 1.0f);

    const float middle = bounds.getCentreY();
    if (alert_) {
        draw::drawSvg(g, {16.0f, middle - 7.0f, 14.0f, 14.0f}, 14.0f, 14.0f, draw::kStroke + draw::strokeWidth(1.6f),
                      "<path d=\"M7 1.5 13 12.3H1zM7 5.6v3M7 10.5v.1\"/>", token("aviso"));
    } else {
        draw::drawSvg(g, {16.0f, middle - 7.0f, 16.0f, 14.0f}, 12.0f, 10.0f, draw::kStroke + draw::strokeWidth(1.8f),
                      "<path d=\"M1.5 5.5 4.5 8.5 10.5 1.5\"/>", token("texto"));
    }

    const auto action = buttonArea();
    const float textRight = (button_.isEmpty() ? closeArea().getX() : action.getX()) - 12.0f;
    const float textX = alert_ ? 42.0f : 44.0f;
    draw::drawText(g, title_, {textX, middle - 19.0f, textRight - textX, 18.0f}, fonts::text(14.0f, 600), token("texto"),
                   juce::Justification::centredLeft);
    draw::drawText(g, detail_, {textX, middle + 2.0f, textRight - textX, 17.0f}, fonts::text(13.0f, 400), token("texto"),
                   juce::Justification::centredLeft);

    if (!button_.isEmpty()) {
        g.setColour(token(alert_ ? "aviso" : "controle"));
        g.fillRoundedRectangle(action, 2.0f);
        const auto ink = token(alert_ ? "texto-inverso" : "texto");
        draw::drawText(g, button_, action.withTrimmedLeft(11.0f), fonts::text(13.0f, 600), ink, juce::Justification::centredLeft);
        if (!shortcut_.isEmpty()) {
            draw::drawText(g, shortcut_, action.withTrimmedRight(11.0f), fonts::number(16.0f), ink,
                           juce::Justification::centredRight);
        }
    }
    const auto cross = closeArea().withSizeKeepingCentre(7.0f, 7.0f);
    g.setColour(token("texto"));
    g.drawLine({cross.getTopLeft(), cross.getBottomRight()}, 1.6f);
    g.drawLine({cross.getTopRight(), cross.getBottomLeft()}, 1.6f);
}

void Toast::mouseUp(const juce::MouseEvent& e)
{
    if (buttonArea().contains(e.position)) {
        dismiss();
        if (onAction) {
            onAction();
        }
    } else if (closeArea().contains(e.position)) {
        dismiss();
    }
}
}  // namespace daw::ui
