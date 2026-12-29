#include "ui/timeline/TimelinePopups.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

namespace daw::ui {
using namespace draw;

MenuPanel::MenuPanel(std::vector<Item> items, float width) : items_(std::move(items)), width_(width)
{
    setSize(static_cast<int>(width_), static_cast<int>(12.0f + static_cast<float>(items_.size()) * 34.0f - 2.0f));
}

void MenuPanel::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 5.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(box.reduced(0.5f), 5.0f, 1.0f);
    for (std::size_t index = 0; index < items_.size(); ++index) {
        const auto& item = items_[index];
        const juce::Rectangle<float> area{6.0f, 6.0f + static_cast<float>(index) * 34.0f, width_ - 12.0f, 32.0f};
        const bool hot = static_cast<int>(index) == hover_ && item.enabled;
        if (hot) {
            g.setColour(token("controle-ativo"));
            g.fillRoundedRectangle(area, 3.0f);
        }
        const auto ink = item.enabled ? token("texto") : token("texto-desabilitado");
        drawText(g, item.label, area.reduced(10.0f, 0.0f), fonts::text(14.0f, 500), ink, juce::Justification::centredLeft);
        if (item.note.isNotEmpty()) {
            drawText(g, item.note, area.reduced(10.0f, 0.0f), fonts::number(16.0f, 500), token("texto-apoio"),
                     juce::Justification::centredRight);
        }
    }
}

int MenuPanel::itemAt(juce::Point<float> at) const
{
    for (std::size_t index = 0; index < items_.size(); ++index) {
        const juce::Rectangle<float> area{6.0f, 6.0f + static_cast<float>(index) * 34.0f, width_ - 12.0f, 32.0f};
        if (area.contains(at)) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

void MenuPanel::mouseMove(const juce::MouseEvent& e)
{
    const int hover = itemAt(e.position);
    if (hover != hover_) {
        hover_ = hover;
        repaint();
    }
}

void MenuPanel::mouseExit(const juce::MouseEvent&)
{
    hover_ = -1;
    repaint();
}

void MenuPanel::mouseUp(const juce::MouseEvent& e)
{
    const int index = itemAt(e.position);
    if (index < 0 || !items_[static_cast<std::size_t>(index)].enabled) {
        return;
    }
    auto action = items_[static_cast<std::size_t>(index)].action;
    if (onDone) {
        onDone();  // o próprio painel é desmontado aqui: não usar 'this' depois
    }
    if (action) {
        action();
    }
}

ColourPicker::ColourPicker(juce::String title, std::optional<juce::Colour> current, bool clip, juce::String note,
                           std::function<void(std::optional<juce::Colour>)> onPick)
    : title_(std::move(title)), current_(current), clip_(clip), note_(std::move(note)), onPick_(std::move(onPick))
{
    const int height = 12 + 24 + 10 + 3 * 28 + 2 * 4 + 12 + (clip_ ? 32 + 8 : 0) + (note_.isNotEmpty() ? 34 : 0);
    setSize(kWidth, height);
}

juce::Rectangle<float> ColourPicker::swatch(int index) const
{
    const float column = index % 8;
    const float row = static_cast<float>(index / 8);
    const float width = (276.0f - 7.0f * 4.0f) / 8.0f;
    return {12.0f + column * (width + 4.0f), 12.0f + 24.0f + 10.0f + row * 32.0f, width, 28.0f};
}

juce::Rectangle<float> ColourPicker::backButton() const
{
    return {12.0f, static_cast<float>(getHeight()) - 12.0f - (note_.isNotEmpty() ? 34.0f : 0.0f) - 32.0f, 276.0f, 32.0f};
}

void ColourPicker::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 5.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(box.reduced(0.5f), 5.0f, 1.0f);
    drawText(g, title_, {12.0f, 12.0f, 276.0f, 24.0f}, fonts::text(15.0f, 700), token("texto"), juce::Justification::centredLeft);

    for (int index = 0; index < 24; ++index) {
        const auto area = swatch(index);
        const auto name = "paleta-" + juce::String(index + 1);
        g.setColour(token(name));
        g.fillRoundedRectangle(area, 2.0f);
        if (current_ && current_->getARGB() == token(name).getARGB()) {
            g.setColour(token("selecao"));
            g.drawRoundedRectangle(area.reduced(1.0f), 2.0f, 2.0f);
        }
    }
    if (clip_) {
        const auto back = backButton();
        g.setColour(token("controle"));
        g.fillRoundedRectangle(back, 3.0f);
        drawText(g, "Voltar \xc3\xa0 cor da faixa", back, fonts::text(13.0f, 600), token("texto"), juce::Justification::centred);
    }
    if (note_.isNotEmpty()) {
        drawText(g, note_, {12.0f, static_cast<float>(getHeight()) - 12.0f - 34.0f, 276.0f, 34.0f}, fonts::text(12.0f, 400),
                 token("texto-apoio"), juce::Justification::centredLeft);
    }
}

void ColourPicker::mouseUp(const juce::MouseEvent& e)
{
    if (clip_ && backButton().contains(e.position)) {
        if (onPick_) {
            onPick_(std::nullopt);
        }
        return;
    }
    for (int index = 0; index < 24; ++index) {
        if (swatch(index).contains(e.position)) {
            const auto colour = token("paleta-" + juce::String(index + 1));
            if (onPick_) {
                onPick_(colour);
            }
            return;
        }
    }
}
}  // namespace daw::ui
