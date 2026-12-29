#include "ui/widgets/LcdField.h"

#include "ui/theme/ThemeStore.h"

namespace daw::ui {
namespace {
constexpr float kGap = 12.0f;
constexpr float kPad = 8.0f;
}  // namespace

LcdField::LcdField()
{
    setInterceptsMouseClicks(false, false);
}

void LcdField::setMain(const juce::String& text, const juce::Font& font)
{
    main_ = text;
    mainFont_ = font;
    repaint();
}

void LcdField::setSecondary(const juce::String& text, const juce::Font& font, bool visible)
{
    secondary_ = text;
    secondaryFont_ = font;
    secondaryVisible_ = visible;
    repaint();
}

void LcdField::setColours(juce::Colour text, juce::Colour border)
{
    textColour_ = text;
    borderColour_ = border;
    repaint();
}

int LcdField::preferredWidth() const
{
    float width = mainFont_.getStringWidthFloat(main_) + 2.0f * kPad;
    if (secondaryVisible_) {
        width += kGap + secondaryFont_.getStringWidthFloat(secondary_);
    }
    return static_cast<int>(width + 0.5f);
}

void LcdField::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(token("visor"));
    g.fillRoundedRectangle(bounds, 1.0f);
    g.setColour(borderColour_);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 1.0f, 1.0f);

    const auto mainColour = dimmed_ ? token("texto-apoio") : textColour_;
    g.setColour(mainColour);
    g.setFont(mainFont_);
    g.drawText(main_, bounds.reduced(kPad, 0.0f), juce::Justification::centredLeft, false);
    if (secondaryVisible_) {
        const auto mainWidth = mainFont_.getStringWidthFloat(main_);
        g.setColour(token("texto"));
        g.setFont(secondaryFont_);
        g.drawText(secondary_, bounds.withTrimmedLeft(kPad + mainWidth + kGap).withTrimmedRight(kPad),
                   juce::Justification::centredLeft, false);
    }
}
}  // namespace daw::ui
