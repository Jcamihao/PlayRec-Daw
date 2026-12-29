#include "ui/widgets/Segment.h"

#include "ui/theme/ThemeStore.h"

namespace daw::ui {
namespace {
constexpr int kPad = 3;
constexpr int kGap = 2;
constexpr int kItemHeight = 26;
}  // namespace

void Segment::setItems(std::vector<Item> items)
{
    for (auto& item : items_) {
        removeChildComponent(item.component);
    }
    items_ = std::move(items);
    for (auto& item : items_) {
        addAndMakeVisible(item.component);
    }
    resized();
}

int Segment::preferredWidth() const
{
    int width = 2 * kPad;
    for (const auto& item : items_) {
        width += item.width;
    }
    if (items_.size() > 1) {
        width += kGap * static_cast<int>(items_.size() - 1);
    }
    return width;
}

void Segment::paint(juce::Graphics& g)
{
    g.setColour(token("campo"));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 2.0f);
}

void Segment::resized()
{
    int x = kPad;
    for (auto& item : items_) {
        item.component->setBounds(x, (getHeight() - kItemHeight) / 2, item.width, kItemHeight);
        x += item.width + kGap;
    }
}
}  // namespace daw::ui
