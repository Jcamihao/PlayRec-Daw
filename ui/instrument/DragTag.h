#pragma once

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>

namespace daw::ui {
// Etiqueta que segue o ponteiro no arrasto de um instrumento: o nome e o que vai acontecer ao soltar.
class DragTag : public juce::Component {
public:
    DragTag() { setInterceptsMouseClicks(false, false); }

    void show(const juce::String& name, const juce::String& hint, juce::Point<int> at)
    {
        name_ = name;
        hint_ = hint;
        const int width = 24 + juce::roundToInt(std::max(fonts::text(13.0f, 700).getStringWidthFloat(name),
                                                         fonts::text(12.0f, 600).getStringWidthFloat(hint) + 12.0f));
        setBounds(at.x + 12, at.y + 12, width, 52);
        setVisible(true);
        toFront(false);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(bounds, 3.0f);
        g.setColour(token("controle-ativo"));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 3.0f, 1.0f);
        g.setColour(token("texto"));
        g.setFont(fonts::text(13.0f, 700));
        g.drawText(name_, bounds.reduced(9.0f, 0.0f).withTrimmedTop(5.0f).withHeight(18.0f), juce::Justification::centredLeft);
        const juce::Rectangle<float> chip{8.0f, 27.0f, fonts::text(12.0f, 600).getStringWidthFloat(hint_) + 14.0f, 19.0f};
        g.setColour(token("destaque"));
        g.fillRoundedRectangle(chip, 2.0f);
        g.setColour(token("destaque-texto"));
        g.setFont(fonts::text(12.0f, 600));
        g.drawText(hint_, chip, juce::Justification::centred);
    }

private:
    juce::String name_, hint_;
};
}  // namespace daw::ui
