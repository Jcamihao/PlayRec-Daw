#include "ui/widgets/ContextMenu.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr float kPad = 6.0f;  // borda de 1 px e padding de 5 px
constexpr float kTitleH = 24.0f;
constexpr float kBannerH = 32.0f;  // faixa de 28 px e 4 px abaixo
constexpr float kRowH = 28.0f;
constexpr float kNoteRowH = 40.0f;
constexpr float kSeparation = 8.0f;

void draw(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, const juce::Font& font, juce::Colour colour,
          juce::Justification justification = juce::Justification::centredLeft)
{
    g.setColour(colour);
    g.setFont(font);
    g.drawText(text, area, justification, true);
}
}  // namespace

ContextMenu::ContextMenu(juce::String title, juce::String banner, std::vector<Item> items)
    : title_(std::move(title)), banner_(std::move(banner)), items_(std::move(items))
{
    const float bottom = items_.empty() ? kPad + kTitleH : rowBounds(items_.size() - 1).getBottom();
    setSize(kWidth, juce::roundToInt(bottom + kPad));
}

juce::Point<int> ContextMenu::placeAt(juce::Point<int> at, juce::Rectangle<int> area) const
{
    const int x = std::max(area.getX() + 4, std::min(at.x + 2, area.getRight() - getWidth() - 8));
    const int y = std::max(area.getY() + 4, std::min(at.y, area.getBottom() - getHeight() - 34));
    return {x, y};
}

juce::Rectangle<float> ContextMenu::rowBounds(std::size_t index) const
{
    float y = kPad + kTitleH + (banner_.isEmpty() ? 0.0f : kBannerH);
    for (std::size_t i = 0;; ++i) {
        const auto& item = items_[i];
        const float height = item.note.isEmpty() ? kRowH : kNoteRowH;
        y += item.separated ? kSeparation : 0.0f;
        if (i == index) {
            return {kPad, y, static_cast<float>(kWidth) - 2.0f * kPad, height};
        }
        y += height;
    }
}

int ContextMenu::itemAt(juce::Point<float> at) const
{
    for (std::size_t index = 0; index < items_.size(); ++index) {
        if (rowBounds(index).contains(at)) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

void ContextMenu::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 3.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(box.reduced(0.5f), 3.0f, 1.0f);

    const float inner = static_cast<float>(kWidth) - 2.0f * kPad;
    draw(g, title_, {kPad + 8.0f, kPad, inner - 16.0f, kTitleH}, fonts::text(12.0f, 600), token("texto-apoio"));
    if (banner_.isNotEmpty()) {
        const juce::Rectangle<float> strip{kPad, kPad + kTitleH, inner, 28.0f};
        g.setColour(token("gravacao-fundo"));
        g.fillRoundedRectangle(strip, 1.0f);
        g.setColour(token("gravacao"));
        g.fillEllipse(strip.getX() + 8.0f, strip.getCentreY() - 4.5f, 9.0f, 9.0f);
        draw(g, banner_, strip.withTrimmedLeft(25.0f), fonts::text(12.0f, 600), token("texto"));
    }
    for (std::size_t index = 0; index < items_.size(); ++index) {
        const auto& item = items_[index];
        const auto area = rowBounds(index);
        if (static_cast<int>(index) == hover_ && item.enabled) {
            g.setColour(token("controle-ativo"));
            g.fillRoundedRectangle(area, 2.0f);
        }
        const auto ink = token(item.enabled ? "texto" : "texto-desabilitado");
        const auto text = area.reduced(8.0f, 0.0f);
        const auto keys = fonts::number(16.0f, 500);
        const float keyW = item.shortcut.isEmpty() ? 0.0f : keys.getStringWidthFloat(item.shortcut) + 10.0f;
        const auto label = text.withTrimmedRight(keyW);
        if (item.note.isEmpty()) {
            draw(g, item.label, label, fonts::text(13.0f, 500), ink);
        } else {
            draw(g, item.label, {label.getX(), label.getY() + 5.0f, label.getWidth(), 16.0f}, fonts::text(13.0f, 500), ink);
            draw(g, item.note, {label.getX(), label.getY() + 23.0f, label.getWidth(), 13.0f}, fonts::text(11.0f, 400),
                 token("texto-apoio"));
        }
        draw(g, item.shortcut, text, keys, token(item.enabled ? "texto-apoio" : "texto-desabilitado"),
             juce::Justification::centredRight);
    }
}

void ContextMenu::mouseMove(const juce::MouseEvent& e)
{
    const int hover = itemAt(e.position);
    if (hover != hover_) {
        hover_ = hover;
        setMouseCursor(hover >= 0 && items_[static_cast<std::size_t>(hover)].enabled ? juce::MouseCursor::PointingHandCursor
                                                                                     : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void ContextMenu::mouseExit(const juce::MouseEvent&)
{
    hover_ = -1;
    repaint();
}

void ContextMenu::mouseUp(const juce::MouseEvent& e)
{
    const int index = itemAt(e.position);
    if (index < 0 || !items_[static_cast<std::size_t>(index)].enabled) {
        return;
    }
    const auto item = items_[static_cast<std::size_t>(index)];
    if (onDone && !item.keepOpen) {
        onDone();  // assíncrono: o menu só sai depois deste clique
    }
    if (item.action) {
        item.action();
    }
}
}  // namespace daw::ui
