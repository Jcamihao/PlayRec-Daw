#pragma once

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Icons.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>

namespace daw::ui {
// O que aparece junto do mouse ao arrastar um timbre: a caixa com o nome e, embaixo, a dica do que soltar faz.
class TimbreDragGhost : public juce::Component {
public:
    TimbreDragGhost() { setInterceptsMouseClicks(false, false); }

    // mouse em coordenadas do pai; o conjunto fica 14 px à direita e 10 abaixo, sem sair da janela.
    void show(const juce::String& name, const juce::String& hint, juce::Point<int> mouse)
    {
        name_ = name;
        hint_ = hint;
        nameWidth_ = static_cast<int>(fonts::text(13.0f, 700).getStringWidthFloat(name)) + 56;
        hintWidth_ = static_cast<int>(fonts::text(13.0f, 700).getStringWidthFloat(hint)) + 22;
        const int width = std::max(nameWidth_, hintWidth_);
        const int height = 70;
        const auto* parent = getParentComponent();
        const int maxX = parent != nullptr ? std::max(0, parent->getWidth() - width - 4) : mouse.x + 14;
        const int maxY = parent != nullptr ? std::max(0, parent->getHeight() - height - 4) : mouse.y + 10;
        setBounds(std::min(mouse.x + 14, maxX), std::min(mouse.y + 10, maxY), width, height);
        setVisible(true);
        toFront(false);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const juce::Rectangle<float> card{0.0f, 0.0f, static_cast<float>(nameWidth_), 40.0f};
        g.setColour(token("controle-ativo"));
        g.fillRoundedRectangle(card, 4.0f);
        g.setColour(token("selecao"));
        g.drawRoundedRectangle(card.reduced(1.0f), 4.0f, 2.0f);
        drawIcon(g, Icon::timbre, {14.0f, 13.0f, 15.0f, 15.0f}, token("texto"));
        g.setColour(token("texto"));
        g.setFont(fonts::text(13.0f, 700));
        g.drawText(name_, card.withTrimmedLeft(38.0f), juce::Justification::centredLeft, false);

        const juce::Rectangle<float> tip{0.0f, 44.0f, static_cast<float>(hintWidth_), 26.0f};
        g.setColour(token("ligado"));
        g.fillRoundedRectangle(tip, 3.0f);
        g.setColour(token("ligado-texto"));
        g.drawText(hint_, tip, juce::Justification::centred, false);
    }

private:
    juce::String name_, hint_;
    int nameWidth_ = 0;
    int hintWidth_ = 0;
};
}  // namespace daw::ui
