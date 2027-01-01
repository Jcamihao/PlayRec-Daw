#include "ui/shell/TitleRow.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"


namespace daw::ui {
namespace {
constexpr int kHeight = 24;
const juce::String kName{"PlayRec "};
const juce::String kSuffix{"DAW"};
const juce::String kTitle{"PlayRec DAW"};
constexpr float kBrandX = 10.0f;
constexpr float kBrandGap = 8.0f;
constexpr float kSymbolSize = 16.0f;
constexpr float kSymbolMargin = 4.0f;
constexpr int kWindowButtons = 120;
const char* const kMenuNames[TitleRow::kMenuCount]{"Arquivo",  "Editar",  "Criar",  "Reprodução",
                                               "Exibir",   "Navegar", "Opções", "Ajuda"};

// Símbolo do FolhaLogo (viewBox 64): faixa 1, faixa 2 e disco de gravação com furo (evenodd).
void paintSymbol(juce::Graphics& g, juce::Rectangle<float> area)
{
    const auto t = juce::AffineTransform::scale(area.getWidth() / 64.0f).translated(area.getX(), area.getY());
    juce::Path bar;
    bar.addRectangle(0.0f, 4.0f, 8.0f, 56.0f);
    g.setColour(token("faixa-1"));
    g.fillPath(bar, t);

    juce::Path slant;
    slant.startNewSubPath(12.0f, 60.0f);
    slant.lineTo(20.0f, 60.0f);
    slant.lineTo(32.0f, 4.0f);
    slant.lineTo(24.0f, 4.0f);
    slant.closeSubPath();
    g.setColour(token("faixa-2"));
    g.fillPath(slant, t);

    juce::Path ring;
    ring.addEllipse(32.0f, 28.0f, 32.0f, 32.0f);
    ring.addEllipse(42.0f, 38.0f, 12.0f, 12.0f);
    ring.setUsingNonZeroWinding(false);
    g.setColour(token("faixa-1"));
    g.fillPath(ring, t);

    g.setColour(token("gravacao"));
    g.fillEllipse(juce::Rectangle<float>{42.0f, 38.0f, 12.0f, 12.0f}.transformedBy(t));
}
}  // namespace

void TitleRow::MenuButton::paintButton(juce::Graphics& g, bool isMouseOver, bool)
{
    if (open) {
        g.fillAll(token("controle-ativo"));
    } else if (isMouseOver) {
        g.fillAll(token("controle-hover"));
    }
    g.setColour(token(open ? "texto" : "texto-apoio"));
    g.setFont(fonts::text(12.0f, 500));
    g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centred, false);
}

void TitleRow::MenuButton::mouseEnter(const juce::MouseEvent& e)
{
    juce::Button::mouseEnter(e);
    if (onEnter) {
        onEnter();
    }
}

TitleRow::TitleRow() : minimise_(Icon::minimise, "Minimizar"), maximise_(Icon::maximise, "Maximizar"), close_(Icon::close, "Fechar")
{
    for (int i = 0; i < kMenuCount; ++i) {
        auto& menu = menus_[static_cast<size_t>(i)];
        menu.setButtonText(juce::String::fromUTF8(kMenuNames[i]));
        menu.onClick = [this, i] { if (onMenu) onMenu(i); };
        menu.onEnter = [this, i] { if (onMenuHover) onMenuHover(i); };
        addAndMakeVisible(menu);
    }
    addAndMakeVisible(minimise_);
    addAndMakeVisible(maximise_);
    addAndMakeVisible(close_);
    minimise_.onClick = [this] { if (onMinimise) onMinimise(); };
    maximise_.onClick = [this] { if (onMaximise) onMaximise(); };
    close_.onClick = [this] { if (onClose) onClose(); };
}

void TitleRow::setProject(const juce::String& name, bool unsaved)
{
    const auto shown = name.isEmpty() ? juce::String::fromUTF8("Sem título") : name;
    if (shown != projectName_ || unsaved != unsaved_) {
        projectName_ = shown;
        unsaved_ = unsaved;
        repaint();
    }
}

void TitleRow::setOpenMenu(int menu)
{
    for (int i = 0; i < kMenuCount; ++i) {
        menus_[static_cast<size_t>(i)].open = i == menu;
        menus_[static_cast<size_t>(i)].repaint();
    }
}

void TitleRow::paint(juce::Graphics& g)
{
    g.setColour(token("fundo"));
    g.fillAll();
    const auto font = fonts::title(15.0f);
    g.setFont(font);
    const float nameWidth = font.getStringWidthFloat(kName);
    g.setColour(token("marca"));
    g.drawText(kName, juce::Rectangle<float>{kBrandX, 0.0f, nameWidth + 2.0f, static_cast<float>(kHeight)},
               juce::Justification::centredLeft, false);
    g.setColour(token("texto-apoio"));
    g.drawText(kSuffix, juce::Rectangle<float>{kBrandX + nameWidth, 0.0f, 60.0f, static_cast<float>(kHeight)},
               juce::Justification::centredLeft, false);
    const float symbolX = kBrandX + font.getStringWidthFloat(kTitle) + kBrandGap;
    paintSymbol(g, {symbolX, (static_cast<float>(kHeight) - kSymbolSize) * 0.5f, kSymbolSize, kSymbolSize});

    // Nome do projeto no centro da janela, com o ponto de "não salvo" antes.
    const auto projectFont = fonts::text(12.0f, 600);
    const float width = projectFont.getStringWidthFloat(projectName_);
    const float dot = unsaved_ ? 14.0f : 0.0f;
    float x = (static_cast<float>(getWidth()) - width - dot) * 0.5f;
    x = std::max(x, static_cast<float>(menus_.back().getRight() + 12));
    if (unsaved_) {
        g.setColour(token("aviso"));
        g.fillEllipse(x, 8.5f, 7.0f, 7.0f);
        x += dot;
    }
    g.setColour(token("texto"));
    g.setFont(projectFont);
    g.drawText(projectName_, juce::Rectangle<float>{x, 0.0f, width + 2.0f, static_cast<float>(kHeight)},
               juce::Justification::centredLeft, false);
}

void TitleRow::resized()
{
    float x = kBrandX + fonts::title(15.0f).getStringWidthFloat(kTitle) + kBrandGap + kSymbolSize + kSymbolMargin +
              kBrandGap;
    const auto font = fonts::text(12.0f, 500);
    for (auto& menu : menus_) {
        const float width = font.getStringWidthFloat(menu.getButtonText()) + 16.0f;
        menu.setBounds(juce::roundToInt(x), 0, juce::roundToInt(x + width) - juce::roundToInt(x), kHeight);
        x += width;
    }
    const int w = getWidth();
    minimise_.setBounds(w - kWindowButtons, 0, 40, kHeight);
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
