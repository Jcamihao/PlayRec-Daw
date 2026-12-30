#include "ui/dialogs/timbres/TimbreDialogs.h"

#include "ui/shell/timbres/TimbreDialogRules.h"
#include "ui/shell/timbres/TimbreList.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Icons.h"
#include "ui/widgets/Text.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr int kPad = 24;
constexpr int kButtonHeight = 34;
constexpr int kChainRow = 22;
constexpr int kChainStep = 27;

void paintPanel(juce::Graphics& g, juce::Component& panel)
{
    auto bounds = panel.getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(bounds, 6.0f);
    g.setColour(token("borda"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);
}

juce::String utf(const std::string& text)
{
    return juce::String::fromUTF8(text.c_str(), static_cast<int>(text.size()));
}

void styleButton(KeyButton& button, const juce::String& text, KeyButton::Role role)
{
    button.setParts({KeyButton::Part::ofText(text)});
    button.setRole(role);
    button.setTextPx(13.0f);
    button.setPadding(16);
}

void paintTitle(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text)
{
    g.setColour(token("texto"));
    g.setFont(fonts::title(20.0f));
    g.drawText(text, area, juce::Justification::centredLeft, true);
}

void paintLabel(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text)
{
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(12.0f, 500));
    g.drawText(text, area, juce::Justification::centredLeft, true);
}

// Linha da cadeia: caixa escura com o nome do plugin (ausente: fundo de aviso).
void paintChainRow(juce::Graphics& g, juce::Rectangle<int> row, const juce::String& text, bool missing)
{
    g.setColour(token(missing ? "aviso-fundo" : "controle"));
    g.fillRect(row);
    g.setColour(token(missing ? "aviso" : "texto"));
    g.setFont(fonts::text(13.0f, 500));
    if (missing) {
        drawIcon(g, Icon::warning, {static_cast<float>(row.getX() + 8), static_cast<float>(row.getCentreY()) - 6.5f, 13.0f, 13.0f},
                 token("aviso"));
    }
    g.drawText(text, row.withTrimmedLeft(missing ? 26 : 10).withTrimmedRight(missing ? 66 : 4), juce::Justification::centredLeft, true);
    if (missing) {
        g.setColour(token("aviso"));
        g.setFont(fonts::text(11.0f, 600));
        g.drawText("Ausente", row.withTrimmedRight(8), juce::Justification::centredRight, false);
    }
}
}  // namespace

// ---------- Salvar timbre ----------

SaveTimbreDialog::SaveTimbreDialog(const juce::String& trackName, const std::vector<TimbreInfo>& existing,
                                   const std::vector<std::string>& chain, const juce::String& initialName)
    : trackName_(trackName),
      existing_(existing),
      chain_(chain),
      group_(timbreGroupFor(trackName.toStdString())),
      favourite_("Favorito"),
      cancel_("Cancelar"),
      save_("Salvar")
{
    name_.setTextToShowWhenEmpty(juce::String::fromUTF8("Dê um nome"), token("texto-apoio"));
    name_.setFont(fonts::text(14.0f, 600));
    name_.setColour(juce::TextEditor::backgroundColourId, token("campo"));
    name_.setColour(juce::TextEditor::outlineColourId, token("borda"));
    name_.setColour(juce::TextEditor::focusedOutlineColourId, token("destaque"));
    name_.setColour(juce::TextEditor::textColourId, token("texto"));
    name_.setIndents(10, 9);
    name_.setText(initialName, juce::dontSendNotification);
    name_.onTextChange = [this] { refresh(); };
    name_.onReturnKey = [this] { confirm(); };
    name_.onEscapeKey = [this] { if (onCancel) onCancel(); };
    addAndMakeVisible(name_);

    for (const char* group : kTimbreGroups) {
        auto button = std::make_unique<KeyButton>(juce::String::fromUTF8(group));
        button->setRole(KeyButton::Role::normal);
        button->setTextPx(13.0f);
        button->setPadding(8);
        button->setParts({KeyButton::Part::ofText(juce::String::fromUTF8(group))});
        button->onClick = [this, name = std::string{group}] {
            group_ = name;
            refresh();
        };
        addAndMakeVisible(*button);
        groups_.push_back(std::move(button));
    }
    favourite_.setParts({KeyButton::Part::ofIcon(Icon::star, 14.0f), KeyButton::Part::ofText("Favorito")});
    favourite_.setTextPx(13.0f);
    favourite_.setPadding(12);
    favourite_.onClick = [this] {
        favorite_ = !favorite_;
        refresh();
    };
    styleButton(cancel_, "Cancelar", KeyButton::Role::normal);
    styleButton(save_, "Salvar", KeyButton::Role::solid);
    cancel_.onClick = [this] { if (onCancel) onCancel(); };
    save_.onClick = [this] { confirm(); };
    for (auto* button : {&favourite_, &cancel_, &save_}) {
        addAndMakeVisible(*button);
    }
    refresh();
}

SaveTimbreDialog::~SaveTimbreDialog() = default;

std::string SaveTimbreDialog::currentName() const
{
    return name_.getText().toStdString();
}

int SaveTimbreDialog::noticeHeight() const
{
    return notice_.isEmpty() ? 0 : 20;
}

// Posições (px) do formulário: o aviso empurra o resto 20 px para baixo.
int SaveTimbreDialog::rowsTop() const
{
    return 218 + noticeHeight();
}

int SaveTimbreDialog::buttonsTop() const
{
    return rowsTop() + static_cast<int>(chain_.size()) * kChainStep + 15;
}

void SaveTimbreDialog::refresh()
{
    const auto clean = cleanTimbreName(currentName());
    const auto* same = clean ? timbres::sameName(existing_, *clean) : nullptr;
    const bool empty = chain_.empty();
    if (empty) {
        notice_ = juce::String::fromUTF8("Esta faixa não tem plugins. Monte uma cadeia antes de salvar como timbre.");
        noticeIsError_ = true;
    } else if (same != nullptr) {
        notice_ = utf("Já existe em " + same->group + ". Salvar troca o antigo por este.");
        noticeIsError_ = true;
    } else {
        notice_ = {};
        noticeIsError_ = false;
    }
    save_.setParts({KeyButton::Part::ofText(same != nullptr ? "Substituir" : "Salvar")});
    save_.setEnabled(clean.has_value() && !empty);
    favourite_.setRole(favorite_ ? KeyButton::Role::on : KeyButton::Role::normal);
    for (std::size_t i = 0; i < groups_.size(); ++i) {
        groups_[i]->setRole(group_ == kTimbreGroups[i] ? KeyButton::Role::on : KeyButton::Role::normal);
    }
    setSize(460, buttonsTop() + 56);
    resized();
    repaint();
}

void SaveTimbreDialog::confirm()
{
    const auto clean = cleanTimbreName(currentName());
    if (!clean || chain_.empty() || !onSave) {
        return;
    }
    const bool replace = timbres::sameName(existing_, *clean) != nullptr;
    onSave(Choice{*clean, group_, favorite_, replace});
}

void SaveTimbreDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    paintTitle(g, {kPad, 18, getWidth() - 2 * kPad, 26}, "Salvar timbre");
    paintLabel(g, {kPad, 49, getWidth() - 2 * kPad, 16}, "Nome");
    if (notice_.isNotEmpty()) {
        g.setColour(token(noticeIsError_ ? "aviso" : "texto-apoio"));
        g.setFont(fonts::text(12.0f, 400));
        g.drawText(notice_, juce::Rectangle<int>{kPad, 120, getWidth() - 2 * kPad, 16}, juce::Justification::centredLeft, true);
    }
    const int base = noticeHeight();
    paintLabel(g, {kPad, 127 + base, getWidth() - 2 * kPad, 16}, "Grupo no navegador");
    paintLabel(g, {kPad, 196 + base, getWidth() - 2 * kPad, 16}, "Cadeia de " + trackName_);
    for (std::size_t i = 0; i < chain_.size(); ++i) {
        paintChainRow(g, {kPad, rowsTop() + static_cast<int>(i) * kChainStep, getWidth() - 2 * kPad, kChainRow},
                      utf(chain_[i]), false);
    }
}

void SaveTimbreDialog::resized()
{
    name_.setBounds(kPad, 74, getWidth() - 2 * kPad, 36);
    const int each = (getWidth() - 2 * kPad) / 4;
    for (std::size_t i = 0; i < groups_.size(); ++i) {
        groups_[i]->setBounds(kPad + static_cast<int>(i) * each, 152 + noticeHeight(), each, 30);
    }
    favourite_.setBounds(kPad, buttonsTop(), 118, kButtonHeight);
    save_.setBounds(getWidth() - kPad - 120, buttonsTop(), 120, kButtonHeight);
    cancel_.setBounds(save_.getX() - 8 - 110, buttonsTop(), 110, kButtonHeight);
}

bool SaveTimbreDialog::keyPressed(const juce::KeyPress& key)
{
    if (key.isKeyCode(juce::KeyPress::returnKey)) {
        confirm();
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::escapeKey)) {
        if (onCancel) onCancel();
        return true;
    }
    return false;
}

// ---------- Trocar a cadeia ----------

ReplaceChainDialog::ReplaceChainDialog(const juce::String& trackName, const std::string& currentName, bool modified,
                                       const std::vector<std::string>& leaving, const juce::String& enteringName,
                                       const std::vector<std::string>& entering, const std::vector<std::string>& missing)
    : trackName_(trackName), enteringName_(enteringName), leaving_(leaving), entering_(entering), missing_(missing),
      saveFirst_("Salvar a atual antes"), cancel_("Cancelar"), replace_("Trocar")
{
    if (currentName.empty()) {
        text_ = juce::String::fromUTF8("A cadeia de agora não está salva como timbre.");
    } else {
        text_ = utf("“" + currentName + "”" + (modified ? " tem alterações que não foram salvas." : " está salvo como está."));
    }
    text_ += " Ctrl+Z traz ela de volta.";
    wrapped_ = fonts::text(14.0f, 400).getStringWidthFloat(text_) > 472.0f;  // uma linha, ou duas (o resto sobe 16 px)
    if (missing_.size() == 1) {
        note_ = utf(missing_.front() + " não está instalado. O som passa direto por ele.");
    } else if (missing_.size() > 1) {
        note_ = juce::String::fromUTF8("Há plugins que não estão instalados. O som passa direto por eles.");
    }
    styleButton(saveFirst_, "Salvar a atual antes", KeyButton::Role::normal);
    styleButton(cancel_, "Cancelar", KeyButton::Role::normal);
    styleButton(replace_, "Trocar", KeyButton::Role::solid);
    saveFirst_.onClick = [this] { if (onSaveFirst) onSaveFirst(); };
    cancel_.onClick = [this] { if (onCancel) onCancel(); };
    replace_.onClick = [this] { if (onReplace) onReplace(); };
    for (auto* button : {&saveFirst_, &cancel_, &replace_}) {
        addAndMakeVisible(*button);
    }
    const int rows = static_cast<int>(std::max(leaving_.size(), entering_.size()));
    const bool note = !note_.isEmpty();
    const int buttonsTop = 113 + shift() + rows * kChainStep - 5 + (note ? 16 + 33 + 19 : 20);
    setSize(520, buttonsTop + 56);
}

ReplaceChainDialog::~ReplaceChainDialog() = default;

void ReplaceChainDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    paintTitle(g, {kPad, 18, getWidth() - 2 * kPad, 26}, "Trocar a cadeia de " + trackName_ + "?");
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(14.0f, 400));
    drawWrapped(g, text_, fonts::text(14.0f, 400), token("texto-apoio"),
                juce::Rectangle<float>{kPad, 56.0f, static_cast<float>(getWidth() - 2 * kPad), wrapped_ ? 40.0f : 24.0f}, 1.45f);

    const int top0 = 113 + shift();
    const int column = (getWidth() - 2 * kPad - 58) / 2;
    const int rightX = kPad + column + 58;
    paintLabel(g, {kPad, top0 - 17, column, 16}, "Sai");
    paintLabel(g, {rightX, top0 - 17, column, 16}, "Entra: " + enteringName_);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(18.0f, 400));
    g.drawText(juce::String::fromUTF8("→"), juce::Rectangle<int>{kPad + column, top0, 58, kChainRow}, juce::Justification::centred, false);
    for (std::size_t i = 0; i < leaving_.size(); ++i) {
        paintChainRow(g, {kPad, top0 + static_cast<int>(i) * kChainStep, column, kChainRow}, utf(leaving_[i]), false);
    }
    for (std::size_t i = 0; i < entering_.size(); ++i) {
        const bool missing = std::find(missing_.begin(), missing_.end(), entering_[i]) != missing_.end();
        paintChainRow(g, {rightX, top0 + static_cast<int>(i) * kChainStep, column, kChainRow}, utf(entering_[i]), missing);
    }
    if (!note_.isEmpty()) {
        const int rows = static_cast<int>(std::max(leaving_.size(), entering_.size()));
        const int top = top0 + rows * kChainStep - 5 + 16;
        g.setColour(token("aviso-fundo"));
        g.fillRect(juce::Rectangle<int>{kPad, top, getWidth() - 2 * kPad, 33});
        g.setColour(token("aviso"));
        g.setFont(fonts::text(13.0f, 400));
        g.drawText(note_, juce::Rectangle<int>{kPad + 12, top, getWidth() - 2 * kPad - 24, 33}, juce::Justification::centredLeft, true);
    }
}

void ReplaceChainDialog::resized()
{
    const int y = getHeight() - 56;
    saveFirst_.setBounds(kPad, y, 137, kButtonHeight);
    replace_.setBounds(getWidth() - kPad - 72, y, 72, kButtonHeight);
    cancel_.setBounds(replace_.getX() - 8 - 80, y, 80, kButtonHeight);
}

bool ReplaceChainDialog::keyPressed(const juce::KeyPress& key)
{
    if (key.isKeyCode(juce::KeyPress::returnKey)) {
        if (onReplace) onReplace();
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::escapeKey)) {
        if (onCancel) onCancel();
        return true;
    }
    return false;
}

// ---------- Apagar timbre ----------

DeleteTimbreDialog::DeleteTimbreDialog(const std::string& name) : name_(utf(name)), cancel_("Cancelar"), remove_("Apagar")
{
    styleButton(cancel_, "Cancelar", KeyButton::Role::normal);
    styleButton(remove_, "Apagar", KeyButton::Role::rec);
    cancel_.onClick = [this] { if (onCancel) onCancel(); };
    remove_.onClick = [this] { if (onDelete) onDelete(); };
    addAndMakeVisible(cancel_);
    addAndMakeVisible(remove_);
    setSize(440, 173);
}

DeleteTimbreDialog::~DeleteTimbreDialog() = default;

void DeleteTimbreDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    paintTitle(g, {kPad, 18, getWidth() - 2 * kPad, 26}, juce::String::fromUTF8("Apagar “") + name_ + juce::String::fromUTF8("”?"));
    drawWrapped(g,
                juce::String::fromUTF8("Ele sai do navegador em todos os projetos, e Ctrl+Z não traz de volta. As faixas que usam este timbre "
                "continuam com o mesmo som."),
                fonts::text(14.0f, 400), token("texto-apoio"),
                juce::Rectangle<float>{kPad, 58.0f, static_cast<float>(getWidth() - 2 * kPad), 44.0f}, 1.5f);
}

void DeleteTimbreDialog::resized()
{
    const int y = getHeight() - 56;
    remove_.setBounds(getWidth() - kPad - 80, y, 80, kButtonHeight);
    cancel_.setBounds(remove_.getX() - 8 - 84, y, 84, kButtonHeight);
}

bool DeleteTimbreDialog::keyPressed(const juce::KeyPress& key)
{
    if (key.isKeyCode(juce::KeyPress::returnKey)) {
        if (onDelete) onDelete();
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::escapeKey)) {
        if (onCancel) onCancel();
        return true;
    }
    return false;
}
}  // namespace daw::ui
