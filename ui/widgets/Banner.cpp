#include "ui/widgets/Banner.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Text.h"

namespace daw::ui {
Banner::Banner(Kind kind)
    : kind_(kind), action_(juce::String::fromUTF8("Ação")), close_(Icon::close, "Fechar aviso")
{
    action_.setRole(KeyButton::Role::solidAlert);
    action_.setTextPx(12.0f);
    action_.setPadding(11);
    action_.setParts({KeyButton::Part::ofText("")});
    action_.onClick = [this] {
        if (onAction) {
            onAction();
        }
    };
    close_.onClick = [this] {
        if (onClose) {
            onClose();
        }
    };
    addAndMakeVisible(action_);
    addAndMakeVisible(close_);
    action_.setVisible(false);
}

void Banner::setMessage(const juce::String& message)
{
    message_ = message;
    repaint();
}

void Banner::setActionText(const juce::String& text)
{
    action_.setVisible(text.isNotEmpty());
    action_.setParts({KeyButton::Part::ofText(text)});
    resized();
}

void Banner::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    if (kind_ == Kind::status) {
        g.setColour(token("aviso-fundo"));
        g.fillRect(bounds);
        g.setColour(token("borda"));
        g.fillRect(0.0f, bounds.getBottom() - 1.0f, bounds.getWidth(), 1.0f);
        drawIcon(g, Icon::warning, {12.0f, 13.0f, 14.0f, 14.0f}, token("aviso"));
        const auto textArea = juce::Rectangle<float>{36.0f, 0.0f, static_cast<float>(getWidth()) - 36.0f, 40.0f};
        const auto right = action_.isVisible() ? static_cast<float>(action_.getX()) - 10.0f : textArea.getRight() - 40.0f;
        g.setColour(token("texto"));
        g.setFont(fonts::text(13.0f, 500));
        g.drawText(message_, textArea.withRight(right), juce::Justification::centredLeft, true);
    } else {
        g.setColour(token("gravacao-fundo"));
        g.fillRoundedRectangle(bounds, 5.0f);
        g.setColour(token("gravacao"));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 5.0f, 1.0f);
        drawIcon(g, Icon::error, {16.0f, 19.0f, 16.0f, 16.0f}, token("gravacao"));
        drawWrapped(g, message_, fonts::text(14.0f, 500), token("texto"),
                    {44.0f, 12.0f, static_cast<float>(getWidth()) - 44.0f - 52.0f, 30.0f}, 1.2f);
    }
}

void Banner::resized()
{
    if (kind_ == Kind::status) {
        close_.setBounds(getWidth() - 12 - 26, (40 - 26) / 2, 26, 26);
        if (action_.isVisible()) {
            const int width = action_.preferredWidth();
            action_.setBounds(close_.getX() - 8 - width, (40 - 26) / 2, width, 26);
        }
    } else {
        close_.setBounds(getWidth() - 12 - 28, 12, 28, 28);
    }
}
}  // namespace daw::ui
