#include "ui/shell/menubar/AppMenu.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Icons.h"

namespace daw::ui {
namespace {
constexpr int kPad = 7;  // 6 de padding + 1 de borda
constexpr int kRowHeight = 28;
constexpr int kRowGap = 1;
constexpr int kSeparation = 8;
}  // namespace

void AppMenu::setRows(std::vector<AppMenuRow> rows)
{
    rows_ = std::move(rows);
    hovered_ = -1;
    const int last = static_cast<int>(rows_.size()) - 1;
    setSize(kWidth, last < 0 ? 2 * kPad : rowBounds(last).getBottom() + kPad);
    repaint();
}

juce::Rectangle<int> AppMenu::rowBounds(int index) const
{
    int y = kPad;
    for (int i = 0; i <= index; ++i) {
        y += (i > 0 ? kRowHeight + kRowGap : 0) + (rows_[static_cast<size_t>(i)].gapBefore ? kSeparation : 0);
    }
    return {kPad, y, kWidth - 2 * kPad, kRowHeight};
}

int AppMenu::rowAt(juce::Point<int> position) const
{
    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        if (rowBounds(i).contains(position)) {
            return i;
        }
    }
    return -1;
}

void AppMenu::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(token("borda"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 3.0f, 1.0f);

    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        const auto& row = rows_[static_cast<size_t>(i)];
        const bool enabled = row.action != nullptr;
        auto area = rowBounds(i);
        if (row.highlighted || (i == hovered_ && enabled)) {
            g.setColour(token("controle-ativo"));
            g.fillRoundedRectangle(area.toFloat(), 2.0f);
        }
        area.reduce(8, 0);
        const auto colour = token(enabled ? "texto" : "texto-desabilitado");
        const auto check = area.removeFromLeft(16).toFloat();
        if (row.checked) {
            drawIcon(g, Icon::check, check.withSizeKeepingCentre(12.0f, 12.0f), colour);
        }
        area.removeFromLeft(8);
        g.setColour(colour);
        g.setFont(fonts::text(13.0f, 500));
        g.drawText(row.label, area, juce::Justification::centredLeft, false);
        g.setColour(token(enabled ? "texto-apoio" : "texto-desabilitado"));
        g.setFont(fonts::number(16.0f));
        g.drawText(row.detail, area, juce::Justification::centredRight, false);
    }
}

void AppMenu::mouseMove(const juce::MouseEvent& e)
{
    const int row = rowAt(e.getPosition());
    if (row != hovered_) {
        hovered_ = row;
        repaint();
    }
}

void AppMenu::mouseUp(const juce::MouseEvent& e)
{
    const int index = rowAt(e.getPosition());
    if (index >= 0 && rows_[static_cast<size_t>(index)].action != nullptr && onPick) {
        onPick(rows_[static_cast<size_t>(index)].action);
    }
}
}  // namespace daw::ui
