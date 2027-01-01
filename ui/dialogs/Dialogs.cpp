#include "ui/dialogs/Dialogs.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Text.h"

namespace daw::ui {
namespace {
constexpr int kPad = 24;

void paintPanel(juce::Graphics& g, juce::Component& panel)
{
    auto bounds = panel.getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(bounds, 6.0f);
    g.setColour(token("borda"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);
}

KeyButton::Part textPart(const juce::String& text)
{
    return KeyButton::Part::ofText(text);
}
}  // namespace

// ---------- Salvar alterações ----------

UnsavedDialog::UnsavedDialog(const juce::String& projectName)
    : projectName_(projectName), discard_(juce::String::fromUTF8("Não salvar")), cancel_("Cancelar"), save_("Salvar")
{
    for (auto* button : {&discard_, &cancel_, &save_}) {
        button->setTextPx(13.0f);
        button->setPadding(16);
        addAndMakeVisible(*button);
    }
    discard_.setParts({textPart(juce::String::fromUTF8("Não salvar"))});
    cancel_.setParts({textPart("Cancelar")});
    save_.setParts({textPart("Salvar")});
    save_.setRole(KeyButton::Role::solid);
    discard_.onClick = [this] { if (onDiscard) onDiscard(); };
    cancel_.onClick = [this] { if (onCancel) onCancel(); };
    save_.onClick = [this] { if (onSave) onSave(); };
    setSize(460, 186);  // depois dos textos: resized() mede os botões
}

void UnsavedDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    g.setColour(token("texto"));
    g.setFont(fonts::title(20.0f));
    g.drawText(juce::String::fromUTF8("Salvar as alterações?"), juce::Rectangle<int>{kPad, kPad, getWidth() - 2 * kPad, 26}.toFloat(),
               juce::Justification::centredLeft, false);
    const auto name = projectName_.isEmpty() ? juce::String{"O projeto"} : projectName_;
    drawWrapped(g, name + juce::String::fromUTF8(" tem mudanças que ainda não foram salvas. Sem salvar, elas se perdem."),
                fonts::text(14.0f, 400), token("texto-apoio"),
                juce::Rectangle<float>{24.0f, 63.0f, static_cast<float>(getWidth() - 2 * kPad), 48.0f}, 1.5f);
}

void UnsavedDialog::resized()
{
    const int y = getHeight() - kPad - 36;
    discard_.setBounds(kPad, y, discard_.preferredWidth(), 36);
    save_.setBounds(getWidth() - kPad - save_.preferredWidth(), y, save_.preferredWidth(), 36);
    cancel_.setBounds(save_.getX() - 8 - cancel_.preferredWidth(), y, cancel_.preferredWidth(), 36);
}

// ---------- Trabalho longo (salvar) ----------

ExportDialog::ExportDialog(const juce::String& fileName, const juce::String& title)
    : fileName_(fileName), title_(title), cancel_("Cancelar")
{
    cancel_.setTextPx(13.0f);
    cancel_.setPadding(16);
    cancel_.setParts({textPart("Cancelar")});
    cancel_.setRole(KeyButton::Role::disabled);
    addAndMakeVisible(cancel_);
    setSize(460, 150);
}

void ExportDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    g.setColour(token("texto"));
    g.setFont(fonts::title(20.0f));
    g.drawText(title_, juce::Rectangle<float>{24.0f, 24.0f, 412.0f, 26.0f}, juce::Justification::centredLeft, false);
    g.setColour(token("campo"));
    g.fillRoundedRectangle(juce::Rectangle<float>{24.0f, 66.0f, 412.0f, 8.0f}, 2.0f);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(13.0f, 400));
    g.drawText(fileName_, juce::Rectangle<float>{24.0f, 90.0f, 300.0f, 36.0f}, juce::Justification::centredLeft, true);
}

void ExportDialog::resized()
{
    cancel_.setBounds(getWidth() - kPad - cancel_.preferredWidth(), getHeight() - kPad - 36, cancel_.preferredWidth(), 36);
}

}  // namespace daw::ui
