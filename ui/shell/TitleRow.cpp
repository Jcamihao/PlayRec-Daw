#include "ui/shell/TitleRow.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <array>

namespace daw::ui {
namespace {
constexpr int kHeight = 24;
const juce::String kName{"PlayRec "};
const juce::String kSuffix{"DAW"};
const juce::String kTitle{"PlayRec DAW"};
constexpr float kSymbolX = 10.0f;
constexpr float kSymbolSize = 16.0f;
constexpr float kBrandX = 32.0f;

// Símbolo do FolhaLogo (viewBox 64): faixa 1, faixa 2 e disco de gravação com furo (evenodd).
void paintSymbol(juce::Graphics& g, juce::Rectangle<float> area)
{
    const auto t = juce::AffineTransform::scale(area.getWidth() / 64.0f).translated(area.getX(), area.getY());
    juce::Path bar;
    bar.addRectangle(2.0f, 6.0f, 8.0f, 52.0f);
    g.setColour(token("faixa-1"));
    g.fillPath(bar, t);

    juce::Path slant;
    slant.startNewSubPath(13.0f, 58.0f);
    slant.lineTo(21.0f, 58.0f);
    slant.lineTo(32.0f, 6.0f);
    slant.lineTo(24.0f, 6.0f);
    slant.closeSubPath();
    g.setColour(token("faixa-2"));
    g.fillPath(slant, t);

    juce::Path ring;
    ring.addEllipse(30.0f, 24.0f, 34.0f, 34.0f);
    ring.addEllipse(39.8f, 33.8f, 14.4f, 14.4f);
    ring.setUsingNonZeroWinding(false);
    g.setColour(token("faixa-1"));
    g.fillPath(ring, t);

    juce::Path record;
    record.addEllipse(39.8f, 33.8f, 14.4f, 14.4f);
    record.addEllipse(45.0f, 39.0f, 4.0f, 4.0f);
    record.setUsingNonZeroWinding(false);
    g.setColour(token("gravacao"));
    g.fillPath(record, t);
}
}  // namespace

TitleRow::ProjectButton::ProjectButton() : juce::Button("Menu do projeto")
{
    setWantsKeyboardFocus(false);
    onClick = [this] {
        if (auto* row = findParentComponentOfClass<TitleRow>()) {
            if (row->onMenu) {
                row->onMenu();
            }
        }
    };
}

void TitleRow::ProjectButton::setLabel(const juce::String& name, bool unsaved)
{
    name_ = name;
    unsaved_ = unsaved;
    setSize(preferredWidth(), 22);
    repaint();
}

int TitleRow::ProjectButton::preferredWidth() const
{
    const auto font = fonts::text(12.0f, 600);
    float width = 8.0f + font.getStringWidthFloat(name_) + 7.0f + 10.0f + 8.0f;
    if (unsaved_) {
        width += 14.0f;
    }
    return static_cast<int>(width + 0.5f);
}

void TitleRow::ProjectButton::paintButton(juce::Graphics& g, bool, bool)
{
    const auto bounds = getLocalBounds().toFloat();
    if (open_) {
        g.setColour(token("controle-ativo"));
        g.fillRoundedRectangle(bounds, 1.0f);
    }
    const auto font = fonts::text(12.0f, 600);
    float x = 8.0f;
    const float centreY = bounds.getCentreY();
    if (unsaved_) {
        g.setColour(token("aviso"));
        g.fillEllipse(x, centreY - 3.5f, 7.0f, 7.0f);
        x += 14.0f;
    }
    const auto width = font.getStringWidthFloat(name_);
    g.setColour(token("texto"));
    g.setFont(font);
    g.drawText(name_, juce::Rectangle<float>{x, 0.0f, width + 2.0f, bounds.getHeight()}, juce::Justification::centredLeft, false);
    x += width + 7.0f;
    drawIcon(g, Icon::chevron, {x, centreY - 5.0f, 10.0f, 10.0f}, token("texto-apoio"));
}

TitleRow::TitleRow() : minimise_(Icon::minimise, "Minimizar"), maximise_(Icon::maximise, "Maximizar"), close_(Icon::close, "Fechar")
{
    addAndMakeVisible(projectButton_);
    addAndMakeVisible(minimise_);
    addAndMakeVisible(maximise_);
    addAndMakeVisible(close_);
    minimise_.onClick = [this] { if (onMinimise) onMinimise(); };
    maximise_.onClick = [this] { if (onMaximise) onMaximise(); };
    close_.onClick = [this] { if (onClose) onClose(); };
}

void TitleRow::setProject(const juce::String& name, bool unsaved)
{
    projectButton_.setLabel(name.isEmpty() ? juce::String::fromUTF8("Sem título") : name, unsaved);
    resized();
}

void TitleRow::paint(juce::Graphics& g)
{
    g.setColour(token("fundo"));
    g.fillAll();
    paintSymbol(g, {kSymbolX, (static_cast<float>(kHeight) - kSymbolSize) * 0.5f, kSymbolSize, kSymbolSize});

    const auto font = fonts::title(15.0f);
    g.setFont(font);
    const float nameWidth = font.getStringWidthFloat(kName);
    g.setColour(token("marca"));
    g.drawText(kName, juce::Rectangle<float>{kBrandX, 0.0f, nameWidth + 2.0f, static_cast<float>(kHeight)},
               juce::Justification::centredLeft, false);
    g.setColour(token("texto-apoio"));
    g.drawText(kSuffix, juce::Rectangle<float>{kBrandX + nameWidth, 0.0f, 60.0f, static_cast<float>(kHeight)},
               juce::Justification::centredLeft, false);
}

void TitleRow::resized()
{
    const int logoEnd = static_cast<int>(kBrandX + fonts::title(15.0f).getStringWidthFloat(kTitle)) + 8;
    projectButton_.setBounds(logoEnd, 1, projectButton_.preferredWidth(), 22);
    const int w = getWidth();
    minimise_.setBounds(w - 120, 0, 40, kHeight);
    maximise_.setBounds(w - 80, 0, 40, kHeight);
    close_.setBounds(w - 40, 0, 40, kHeight);
}

void TitleRow::mouseDown(const juce::MouseEvent& e)
{
    dragger_.startDraggingComponent(getTopLevelComponent(), e);
}

void TitleRow::mouseDrag(const juce::MouseEvent& e)
{
    dragger_.dragComponent(getTopLevelComponent(), e, nullptr);
}
}  // namespace daw::ui
