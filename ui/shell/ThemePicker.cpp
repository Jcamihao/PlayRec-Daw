#include "ui/shell/ThemePicker.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Text.h"

#include <array>

namespace daw::ui {
namespace {
constexpr int kPad = 10;
constexpr int kTitleHeight = 36;
constexpr int kCardHeight = 88;
constexpr int kCardGap = 4;
constexpr int kPreviewWidth = 136;
constexpr int kPreviewHeight = 68;

// Linhas da miniatura: (folga antes, largura) em % do espaço da linha, sempre da cor de clipe da faixa.
struct PreviewClip {
    float gapPct;
    float widthPct;
};
const std::array<std::array<PreviewClip, 2>, 4> kPreviewRows{{
    {{{0.0f, 38.0f}, {0.0f, 46.0f}}},
    {{{14.0f, 34.0f}, {0.0f, 30.0f}}},
    {{{0.0f, 46.0f}, {0.0f, 24.0f}}},
    {{{20.0f, 30.0f}, {0.0f, 34.0f}}},
}};

void paintPreview(juce::Graphics& g, juce::Rectangle<float> area, const Theme& theme)
{
    g.setColour(theme.colour("fundo"));
    g.fillRoundedRectangle(area, 3.0f);
    g.setColour(theme.colour("borda"));
    g.drawRoundedRectangle(area.reduced(0.5f), 3.0f, 1.0f);

    auto inner = area.reduced(1.0f);
    const auto header = inner.removeFromTop(16.0f);
    g.setColour(theme.colour("superficie"));
    g.fillRect(header);
    g.setColour(theme.colour("destaque"));
    g.fillRect(header.getCentreX() - 14.0f, header.getCentreY() - 4.5f, 16.0f, 9.0f);
    g.setColour(theme.colour("gravacao"));
    g.fillRect(header.getCentreX() + 5.0f, header.getCentreY() - 4.5f, 9.0f, 9.0f);

    auto body = inner.reduced(4.0f, 4.0f);
    const float rowHeight = (body.getHeight() - 3.0f * 3.0f) / 4.0f;
    for (size_t row = 0; row < kPreviewRows.size(); ++row) {
        auto line = body.removeFromTop(rowHeight);
        body.removeFromTop(3.0f);
        const auto colour = theme.colour("faixa-" + juce::String(static_cast<int>(row) + 1));
        g.setColour(colour);
        const auto track = line.removeFromLeft(9.0f);
        g.fillRect(track.withHeight(rowHeight));
        line.removeFromLeft(2.0f);
        const float span = line.getWidth();
        for (const auto& clip : kPreviewRows[row]) {
            const float start = line.getX() + span * clip.gapPct / 100.0f;
            g.setColour(theme.colour("clipe-" + juce::String(static_cast<int>(row) + 1)));
            g.fillRect(juce::Rectangle<float>{start, line.getY(), span * clip.widthPct / 100.0f, rowHeight});
        }
    }
}
}  // namespace

ThemePicker::Card::Card(int themeIndex) : index_(themeIndex)
{
}

void ThemePicker::Card::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    auto& store = ThemeStore::instance();
    const auto& theme = store.theme(index_);
    if (selected_) {
        g.setColour(token("controle"));
        g.fillRoundedRectangle(bounds, 4.0f);
        g.setColour(token("destaque"));
        g.drawRoundedRectangle(bounds.reduced(1.0f), 4.0f, 2.0f);
    }
    paintPreview(g, {10.0f, 10.0f, kPreviewWidth, kPreviewHeight}, theme);

    const float textX = 10.0f + kPreviewWidth + 14.0f;
    g.setColour(token("texto"));
    g.setFont(fonts::text(15.0f, 600));
    g.drawText(theme.name(), juce::Rectangle<float>{textX, 14.0f, bounds.getWidth() - textX - 40.0f, 20.0f},
               juce::Justification::centredLeft, false);
    drawWrapped(g, ThemeStore::description(theme.id()), fonts::text(12.0f, 400), token("texto-apoio"),
                {textX, 38.0f, bounds.getWidth() - textX - 40.0f, 36.0f}, 1.35f);
    if (selected_) {
        const juce::Rectangle<float> badge{bounds.getRight() - 30.0f, bounds.getCentreY() - 10.0f, 20.0f, 20.0f};
        g.setColour(token("destaque"));
        g.fillEllipse(badge);
        drawIcon(g, Icon::check, badge.reduced(4.0f), token("destaque-texto"));
    }
}

void ThemePicker::Card::mouseUp(const juce::MouseEvent&)
{
    ThemeStore::instance().select(ThemeStore::instance().theme(index_).id(), true);
}

ThemePicker::ThemePicker() : close_(Icon::close, "Fechar seletor de tema")
{
    setSize(kWidth, preferredHeight());
    close_.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible(close_);
    for (int i = 0; i < ThemeStore::instance().count(); ++i) {
        cards_.push_back(std::make_unique<Card>(i));
        addAndMakeVisible(*cards_.back());
    }
    refresh();
}

int ThemePicker::preferredHeight() const
{
    const int count = static_cast<int>(cards_.size());
    return 2 * kPad + kTitleHeight + count * kCardHeight + (count - 1) * kCardGap + 2;
}

void ThemePicker::refresh()
{
    const auto& current = ThemeStore::instance().current().id();
    for (size_t i = 0; i < cards_.size(); ++i) {
        cards_[i]->setSelected(ThemeStore::instance().theme(static_cast<int>(i)).id() == current);
    }
}

void ThemePicker::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(bounds, 6.0f);
    g.setColour(token("borda"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);
    g.setColour(token("texto"));
    g.setFont(fonts::text(16.0f, 700));
    g.drawText("Tema", juce::Rectangle<float>{kPad + 8.0f, kPad + 2.0f, 200.0f, 28.0f}, juce::Justification::centredLeft, false);
}

void ThemePicker::resized()
{
    close_.setBounds(getWidth() - kPad - 28, kPad + 2, 28, 28);
    int y = kPad + kTitleHeight;
    for (auto& card : cards_) {
        card->setBounds(kPad - 4, y, getWidth() - 2 * kPad + 8, kCardHeight);
        y += kCardHeight + kCardGap;
    }
}
}  // namespace daw::ui
