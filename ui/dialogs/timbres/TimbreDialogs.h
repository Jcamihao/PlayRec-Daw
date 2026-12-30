#pragma once

#include "core/Timbre.h"
#include "ui/widgets/KeyButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace daw::ui {
// Salvar timbre (460 px): nome, grupo e favorito. Nome repetido vira "Substituir", com aviso.
// Enter confirma, Esc cancela. Quem abre (MainView::showModal) dá o foco com grabKeyboardFocus().
class SaveTimbreDialog : public juce::Component {
public:
    struct Choice {
        std::string name;
        std::string group;
        bool favorite;
        bool replace;  // true quando o nome já existia: o antigo é trocado por este
    };
    SaveTimbreDialog(const juce::String& trackName, const std::vector<TimbreInfo>& existing, bool chainEmpty);
    ~SaveTimbreDialog() override;

    std::function<void(const Choice&)> onSave;
    std::function<void()> onCancel;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void refresh();  // botão, aviso e grupos conforme nome, repetido e cadeia
    void confirm();
    std::string currentName() const;

    std::vector<TimbreInfo> existing_;
    bool chainEmpty_;
    std::string group_;
    bool favorite_ = false;
    juce::TextEditor name_;
    std::vector<std::unique_ptr<KeyButton>> groups_;
    KeyButton favourite_, cancel_, save_;
    juce::String notice_;
    bool noticeIsError_ = false;
};

// Trocar a cadeia (520 px): a cadeia atual tem alterações (ou não é um timbre). Enter troca, Esc cancela.
class ReplaceChainDialog : public juce::Component {
public:
    // currentName vazio = a cadeia não é um timbre salvo; modified = tem alterações que se perdem.
    ReplaceChainDialog(const juce::String& trackName, const std::string& currentName, bool modified, bool missingPlugins);
    ~ReplaceChainDialog() override;

    std::function<void()> onSaveFirst;  // "Salvar a atual antes": abre Salvar, e depois troca
    std::function<void()> onReplace;
    std::function<void()> onCancel;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    juce::String trackName_, text_;
    bool missingPlugins_;
    KeyButton saveFirst_, cancel_, replace_;
};

// Apagar timbre (440 px). Ctrl+Z não traz de volta. Enter apaga, Esc cancela.
class DeleteTimbreDialog : public juce::Component {
public:
    explicit DeleteTimbreDialog(const std::string& name);
    ~DeleteTimbreDialog() override;

    std::function<void()> onDelete;
    std::function<void()> onCancel;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    juce::String name_;
    KeyButton cancel_, remove_;
};
}  // namespace daw::ui
