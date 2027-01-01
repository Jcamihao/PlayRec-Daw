#include "ui/shell/ThemePicker.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Icons.h"
#include "ui/widgets/Text.h"

#include <array>

namespace daw::ui {
namespace {
constexpr int kPreviewWidth = 104;
constexpr int kPreviewHeight = 62;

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

    const auto body = inner.reduced(4.0f, 4.0f);
    const float rowHeight = (body.getHeight() - 3.0f * 3.0f) / 4.0f;
    for (size_t row = 0; row < kPreviewRows.size(); ++row) {
        const float y = body.getY() + static_cast<float>(row) * (rowHeight + 3.0f);
        const auto number = juce::String(static_cast<int>(row) + 1);
        g.setColour(theme.colour("faixa-" + number));
        g.fillRoundedRectangle(body.getX(), y, 9.0f, rowHeight, 2.0f);
        // Como no flex do mockup: trilho 9, folga, clipe, clipe, com 2 px entre os itens.
        const float span = body.getWidth();
        const auto& clips = kPreviewRows[row];
        float x = body.getX() + 9.0f + 2.0f + span * clips[0].gapPct / 100.0f + 2.0f;
        g.setColour(theme.colour("clipe-" + number));
        for (const auto& clip : clips) {
            const float width = span * clip.widthPct / 100.0f;
            g.fillRoundedRectangle(x, y, width, rowHeight, 2.0f);
            x += width + 2.0f;
        }
    }
}
}  // namespace

ThemeCard::ThemeCard(int themeIndex) : index_(themeIndex)
{
}

void ThemeCard::paint(juce::Graphics& g)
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
    paintPreview(g, {8.0f, 6.0f, kPreviewWidth, kPreviewHeight}, theme);

    const float textX = 8.0f + kPreviewWidth + 11.0f;
    g.setColour(token("texto"));
    g.setFont(fonts::text(15.0f, 600));
    g.drawText(theme.name(), juce::Rectangle<float>{textX, 14.0f, bounds.getWidth() - textX - 40.0f, 20.0f},
               juce::Justification::centredLeft, false);
    drawWrapped(g, ThemeStore::description(theme.id()), fonts::text(12.0f, 400), token("texto-apoio"),
                {textX, 35.0f, bounds.getWidth() - textX - 40.0f, 34.0f}, 1.35f);
    if (selected_) {
        const juce::Rectangle<float> badge{bounds.getRight() - 36.0f, bounds.getCentreY() - 10.0f, 20.0f, 20.0f};
        g.setColour(token("destaque"));
        g.fillEllipse(badge);
        drawIcon(g, Icon::check, badge.reduced(4.0f), token("destaque-texto"));
    }
}

void ThemeCard::mouseUp(const juce::MouseEvent&)
{
    ThemeStore::instance().select(ThemeStore::instance().theme(index_).id(), true);
}

}  // namespace daw::ui
