#include "ui/widgets/LcdField.h"

#include "ui/theme/ThemeStore.h"

#include <algorithm>
#include <cstdlib>

namespace daw::ui {
namespace {
constexpr float kGap = 12.0f;
constexpr float kPad = 9.0f;  // 8 de padding + 1 de borda
}  // namespace

LcdField::LcdField()
{
    setWantsKeyboardFocus(false);
}

void LcdField::setMain(const juce::String& text, const juce::Font& font)
{
    main_ = text;
    mainFont_ = font;
    repaint();
}

void LcdField::setDotFont(const juce::Font& font, float mainMinWidth)
{
    dotFont_ = font;
    hasDotFont_ = true;
    mainMinWidth_ = mainMinWidth;
}

void LcdField::setSecondary(const juce::String& text, const juce::Font& font, bool visible)
{
    secondary_ = text;
    secondaryFont_ = font;
    secondaryVisible_ = visible;
    repaint();
}

float LcdField::mainWidth() const
{
    float width = 0.0f;
    if (!hasDotFont_) {
        width = mainFont_.getStringWidthFloat(main_);
    } else {
        for (int i = 0; i < main_.length(); ++i) {
            const auto letter = main_.substring(i, i + 1);
            width += (letter == "." ? dotFont_ : mainFont_).getStringWidthFloat(letter);
        }
    }
    return std::max(width, mainMinWidth_);
}

int LcdField::preferredWidth() const
{
    float width = mainWidth() + 2.0f * kPad;
    if (secondaryVisible_) {
        width += kGap + secondaryFont_.getStringWidthFloat(secondary_);
    }
    return static_cast<int>(width + 0.5f);
}

void LcdField::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(token("visor"));
    g.fillRoundedRectangle(bounds, 1.0f);
    g.setColour(token(editor_ != nullptr ? "selecao" : "campo"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 1.0f, 1.0f);
    if (editor_ != nullptr) {
        return;
    }

    g.setColour(token(dimmed_ ? "texto-apoio" : "visor-texto"));
    if (!hasDotFont_) {
        g.setFont(mainFont_);
        // Campos sem texto secundário têm largura fixa e o valor fica no centro.
        g.drawText(main_, bounds, secondaryFont_.getHeight() > 0.0f && secondary_.isNotEmpty()
                                      ? juce::Justification::centredLeft
                                      : juce::Justification::centred,
                   false);
    } else {
        // Linha de base única, para o ponto (outra fonte) alinhar com os dígitos.
        const float baseline = (bounds.getHeight() + mainFont_.getAscent() - mainFont_.getDescent()) * 0.5f;
        juce::GlyphArrangement glyphs;
        float x = kPad;
        if (rightPad_ >= 0.0f) {
            float total = 0.0f;
            for (int i = 0; i < main_.length(); ++i) {
                const auto letter = main_.substring(i, i + 1);
                total += (letter == "." ? dotFont_ : mainFont_).getStringWidthFloat(letter);
            }
            x = bounds.getWidth() - rightPad_ - total;
        }
        for (int i = 0; i < main_.length(); ++i) {
            const auto letter = main_.substring(i, i + 1);
            const auto& font = letter == "." ? dotFont_ : mainFont_;
            glyphs.addLineOfText(font, letter, x, baseline);
            x += font.getStringWidthFloat(letter);
        }
        glyphs.draw(g);
    }
    if (secondaryVisible_) {
        g.setColour(token(dimmed_ ? "texto-apoio" : "visor-texto"));
        g.setFont(secondaryFont_);
        g.drawText(secondary_, bounds.withTrimmedLeft(kPad + mainWidth() + kGap), juce::Justification::centredLeft, false);
    }
}

void LcdField::mouseDown(const juce::MouseEvent&)
{
    dragged_ = false;
    dragSteps_ = 0;
}

void LcdField::mouseDrag(const juce::MouseEvent& e)
{
    if (!onNudge || dimmed_ || editor_ != nullptr) {
        return;
    }
    const bool fine = e.mods.isShiftDown();
    const int steps = -e.getDistanceFromDragStartY() / 4;  // um passo a cada 4 px
    if (steps == dragSteps_ || (!dragged_ && std::abs(e.getDistanceFromDragStartY()) < 4)) {
        return;
    }
    onNudge(steps - dragSteps_, fine, dragged_);
    dragSteps_ = steps;
    dragged_ = true;
}

void LcdField::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (!onNudge || dimmed_ || editor_ != nullptr || wheel.deltaY == 0.0f) {
        juce::Component::mouseWheelMove(e, wheel);
        return;
    }
    const auto now = juce::Time::getMillisecondCounter();
    const bool continuing = now - lastWheel_ < 600;
    lastWheel_ = now;
    onNudge(wheel.deltaY > 0.0f ? 1 : -1, e.mods.isShiftDown(), continuing);
}

void LcdField::mouseUp(const juce::MouseEvent& e)
{
    if (dragged_ || !onEdit || dimmed_ || editor_ != nullptr || !getLocalBounds().contains(e.getPosition())) {
        return;
    }
    editor_ = std::make_unique<juce::TextEditor>();
    editor_->setFont(mainFont_);
    editor_->setJustification(juce::Justification::centred);
    editor_->setInputRestrictions(6, "0123456789,.");
    editor_->setColour(juce::TextEditor::backgroundColourId, token("visor"));
    editor_->setColour(juce::TextEditor::textColourId, token("texto"));
    editor_->setColour(juce::TextEditor::highlightColourId, token("controle-ativo"));
    editor_->setColour(juce::TextEditor::highlightedTextColourId, token("texto"));
    editor_->setColour(juce::TextEditor::outlineColourId, token("selecao"));
    editor_->setColour(juce::TextEditor::focusedOutlineColourId, token("selecao"));
    editor_->setIndents(0, 0);
    editor_->setText(main_, false);
    editor_->onReturnKey = [this] { finishEdit(true); };
    editor_->onEscapeKey = [this] { finishEdit(false); };
    editor_->onFocusLost = [this] { finishEdit(true); };
    addAndMakeVisible(*editor_);
    editor_->setBounds(getLocalBounds());
    editor_->grabKeyboardFocus();
    editor_->selectAll();
    repaint();
}

void LcdField::finishEdit(bool commit)
{
    // O editor não pode ser destruído dentro do próprio aviso.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<LcdField>{this}, commit] {
        if (safe == nullptr || safe->editor_ == nullptr) {
            return;
        }
        const auto text = safe->editor_->getText();
        // solta antes de destruir: o aviso de foco perdido não entra de novo
        const auto editor = std::move(safe->editor_);
        const bool hadFocus = editor->hasKeyboardFocus(true);
        safe->repaint();
        if (auto* parent = safe->getParentComponent(); parent != nullptr && hadFocus) {
            parent->grabKeyboardFocus();
        }
        if (commit && safe->onEdit) {
            safe->onEdit(text);
        }
    });
}
}  // namespace daw::ui
