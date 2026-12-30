#include "ui/dialogs/timbres/TimbreDialogs.h"

#include "ui/shell/timbres/TimbreDialogRules.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Text.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr int kPad = 24;
constexpr int kButtonHeight = 36;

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
}  // namespace

// ---------- Salvar timbre ----------

SaveTimbreDialog::SaveTimbreDialog(const juce::String& trackName, const std::vector<TimbreInfo>& existing, bool chainEmpty)
    : existing_(existing),
      chainEmpty_(chainEmpty),
      group_(timbreGroupFor(trackName.toStdString())),
      favourite_("Favorito"),
      cancel_("Cancelar"),
      save_("Salvar")
{
    name_.setTextToShowWhenEmpty("Dê um nome", token("texto-apoio"));
    name_.setFont(fonts::text(14.0f, 400));
    name_.setColour(juce::TextEditor::backgroundColourId, token("campo"));
    name_.setColour(juce::TextEditor::outlineColourId, token("borda"));
    name_.setColour(juce::TextEditor::focusedOutlineColourId, token("selecao"));
    name_.setColour(juce::TextEditor::textColourId, token("texto"));
    name_.setIndents(10, 9);
    name_.onTextChange = [this] { refresh(); };
    name_.onReturnKey = [this] { confirm(); };
    name_.onEscapeKey = [this] { if (onCancel) onCancel(); };
    addAndMakeVisible(name_);

    for (const char* group : kTimbreGroups) {
        auto button = std::make_unique<KeyButton>(group);
        button->setRole(KeyButton::Role::normal);
        button->setTextPx(13.0f);
        button->setPadding(8);
        button->setParts({KeyButton::Part::ofText(group)});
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
    setSize(460, 340);
    refresh();
}

SaveTimbreDialog::~SaveTimbreDialog() = default;

std::string SaveTimbreDialog::currentName() const
{
    return name_.getText().toStdString();
}

void SaveTimbreDialog::refresh()
{
    const auto clean = cleanTimbreName(currentName());
    const auto* same = clean ? timbres::sameName(existing_, *clean) : nullptr;
    if (chainEmpty_) {
        notice_ = "Esta faixa não tem plugins. Monte uma cadeia antes de salvar como timbre.";
        noticeIsError_ = true;
    } else if (same != nullptr) {
        notice_ = utf("Já existe em " + same->group + ". Salvar troca o antigo por este.");
        noticeIsError_ = true;
    } else {
        notice_ = {};
        noticeIsError_ = false;
    }
    save_.setParts({KeyButton::Part::ofText(same != nullptr ? "Substituir" : "Salvar")});
    save_.setEnabled(clean.has_value() && !chainEmpty_);
    favourite_.setRole(favorite_ ? KeyButton::Role::on : KeyButton::Role::normal);
    for (std::size_t i = 0; i < groups_.size(); ++i) {
        groups_[i]->setRole(group_ == kTimbreGroups[i] ? KeyButton::Role::on : KeyButton::Role::normal);
    }
    repaint();
}

void SaveTimbreDialog::confirm()
{
    const auto clean = cleanTimbreName(currentName());
    if (!clean || chainEmpty_ || !onSave) {
        return;
    }
    const bool replace = timbres::sameName(existing_, *clean) != nullptr;
    onSave(Choice{*clean, group_, favorite_, replace});
}

void SaveTimbreDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    paintTitle(g, {kPad, kPad, getWidth() - 2 * kPad, 26}, "Salvar timbre");
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(12.0f, 400));
    g.drawText("Nome", juce::Rectangle<int>{kPad, 62, getWidth() - 2 * kPad, 16}, juce::Justification::centredLeft, false);
    if (notice_.isNotEmpty()) {
        drawWrapped(g, notice_, fonts::text(12.0f, 400), token(noticeIsError_ ? "aviso" : "texto-apoio"),
                    juce::Rectangle<float>{kPad, 122.0f, static_cast<float>(getWidth() - 2 * kPad), 30.0f}, 1.3f);
    }
    g.setColour(token("texto-apoio"));
    g.drawText("Grupo", juce::Rectangle<int>{kPad, 158, getWidth() - 2 * kPad, 16}, juce::Justification::centredLeft, false);
}

void SaveTimbreDialog::resized()
{
    name_.setBounds(kPad, 80, getWidth() - 2 * kPad, 36);
    const int gap = 6;
    const int each = (getWidth() - 2 * kPad - gap * 3) / 4;
    for (std::size_t i = 0; i < groups_.size(); ++i) {
        groups_[i]->setBounds(kPad + static_cast<int>(i) * (each + gap), 178, each, 32);
    }
    favourite_.setBounds(kPad, 222, 130, 32);
    const int y = getHeight() - kPad - kButtonHeight;
    save_.setBounds(getWidth() - kPad - 120, y, 120, kButtonHeight);
    cancel_.setBounds(save_.getX() - 8 - 110, y, 110, kButtonHeight);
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

ReplaceChainDialog::ReplaceChainDialog(const juce::String& trackName, const std::string& currentName, bool modified, bool missingPlugins)
    : trackName_(trackName), missingPlugins_(missingPlugins), saveFirst_("Salvar a atual antes"), cancel_("Cancelar"), replace_("Trocar")
{
    if (currentName.empty()) {
        text_ = "A cadeia de agora não está salva como timbre.";
    } else {
        text_ = utf("“" + currentName + "”" + (modified ? " tem alterações que não foram salvas." : " está salvo como está."));
    }
    text_ += " Ctrl+Z traz ela de volta.";
    if (missingPlugins) {
        text_ += " Falta plugin: no lugar dele, o som passa direto.";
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
    setSize(520, 180);
}

ReplaceChainDialog::~ReplaceChainDialog() = default;

void ReplaceChainDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    paintTitle(g, {kPad, kPad, getWidth() - 2 * kPad, 26}, "Trocar a cadeia de " + trackName_ + "?");
    drawWrapped(g, text_, fonts::text(14.0f, 400), token("texto-apoio"),
                juce::Rectangle<float>{kPad, 62.0f, static_cast<float>(getWidth() - 2 * kPad), 56.0f}, 1.45f);
}

void ReplaceChainDialog::resized()
{
    const int y = getHeight() - kPad - kButtonHeight;
    saveFirst_.setBounds(kPad, y, 190, kButtonHeight);
    replace_.setBounds(getWidth() - kPad - 110, y, 110, kButtonHeight);
    cancel_.setBounds(replace_.getX() - 8 - 110, y, 110, kButtonHeight);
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
    styleButton(remove_, "Apagar", KeyButton::Role::solidAlert);
    cancel_.onClick = [this] { if (onCancel) onCancel(); };
    remove_.onClick = [this] { if (onDelete) onDelete(); };
    addAndMakeVisible(cancel_);
    addAndMakeVisible(remove_);
    setSize(440, 200);
}

DeleteTimbreDialog::~DeleteTimbreDialog() = default;

void DeleteTimbreDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    paintTitle(g, {kPad, kPad, getWidth() - 2 * kPad, 26}, "Apagar “" + name_ + "”?");
    drawWrapped(g,
                "Ele sai do navegador em todos os projetos, e Ctrl+Z não traz de volta. As faixas que usam este timbre "
                "continuam com o mesmo som.",
                fonts::text(14.0f, 400), token("texto-apoio"),
                juce::Rectangle<float>{kPad, 62.0f, static_cast<float>(getWidth() - 2 * kPad), 70.0f}, 1.5f);
}

void DeleteTimbreDialog::resized()
{
    const int y = getHeight() - kPad - kButtonHeight;
    remove_.setBounds(getWidth() - kPad - 110, y, 110, kButtonHeight);
    cancel_.setBounds(remove_.getX() - 8 - 110, y, 110, kButtonHeight);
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
