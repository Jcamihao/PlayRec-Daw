#include "ui/widgets/MenuList.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr int kPad = 6;
constexpr int kRowHeight = 34;
constexpr int kDividerHeight = 9;
constexpr int kRowGap = 2;
constexpr int kDividerInset = 6;
}  // namespace

void MenuList::setRows(std::vector<MenuRow> rows)
{
    rows_ = std::move(rows);
    hovered_ = -1;
    setSize(kWidth, preferredHeight());
    repaint();
}

int MenuList::preferredHeight() const
{
    int height = 2 * kPad + 2;  // padding e borda
    for (const auto& row : rows_) {
        height += row.divider ? kDividerHeight : kRowHeight;
    }
    return height + kRowGap * std::max(0, static_cast<int>(rows_.size()) - 1);
}

juce::Rectangle<int> MenuList::rowBounds(int index) const
{
    int y = kPad + 1;
    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        const auto& row = rows_[static_cast<size_t>(i)];
        const int height = row.divider ? kDividerHeight : kRowHeight;
        if (i == index) {
            return {kPad + 1, y, getWidth() - 2 * kPad - 2, height};
        }
        y += height + kRowGap;
    }
    return {};
}

int MenuList::rowAt(juce::Point<int> position) const
{
    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        if (rowBounds(i).contains(position)) {
            return i;
        }
    }
    return -1;
}

void MenuList::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(bounds, 5.0f);
    g.setColour(token("borda"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 5.0f, 1.0f);

    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        const auto& row = rows_[static_cast<size_t>(i)];
        const auto area = rowBounds(i);
        if (row.divider) {
            g.setColour(token("borda"));
            g.fillRect(area.getX() + kDividerInset, area.getCentreY(), area.getWidth() - 2 * kDividerInset, 1);
            continue;
        }
        const bool hot = i == hovered_ && row.enabled;
        if (row.primary) {
            g.setColour(token("controle-ativo"));
            g.fillRoundedRectangle(area.toFloat(), 3.0f);
        } else if (hot) {
            g.setColour(token("controle-hover"));
            g.fillRoundedRectangle(area.toFloat(), 3.0f);
        }
        const auto labelColour = row.enabled ? token("texto") : token("texto-desabilitado");
        g.setColour(labelColour);
        g.setFont(fonts::text(13.0f, 500));
        g.drawText(row.label, area.reduced(10, 0), juce::Justification::centredLeft, false);
        if (row.detail.isNotEmpty()) {
            g.setColour(token("texto-apoio"));
            g.setFont(fonts::number(16.0f));
            g.drawText(row.detail, area.reduced(10, 0), juce::Justification::centredRight, false);
        }
    }
}

void MenuList::mouseMove(const juce::MouseEvent& e)
{
    const int row = rowAt(e.getPosition());
    if (row != hovered_) {
        hovered_ = row;
        repaint();
    }
}

void MenuList::mouseUp(const juce::MouseEvent& e)
{
    const int index = rowAt(e.getPosition());
    if (index < 0) {
        return;
    }
    const auto& row = rows_[static_cast<size_t>(index)];
    if (!row.divider && row.enabled && onPick) {
        onPick(row.id);
    }
}
}  // namespace daw::ui
