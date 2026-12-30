#pragma once

#include "core/Timbre.h"
#include "ui/widgets/KeyButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace daw::ui {
// Salvar timbre (460 px): nome, grupo, cadeia da faixa e favorito. Nome repetido vira "Substituir", com aviso.
// Enter confirma, Esc cancela. Quem abre (MainView::showModal) dá o foco com grabKeyboardFocus().
class SaveTimbreDialog : public juce::Component {
public:
    struct Choice {
        std::string name;
        std::string group;
        bool favorite;
        bool replace;  // true quando o nome já existia: o antigo é trocado por este
    };
    // chain: nomes dos plugins da faixa, na ordem; vazia = a faixa não tem cadeia para salvar.
    SaveTimbreDialog(const juce::String& trackName, const std::vector<TimbreInfo>& existing,
                     const std::vector<std::string>& chain, const juce::String& initialName = {});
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
    int noticeHeight() const;
    int rowsTop() const;
    int buttonsTop() const;

    juce::String trackName_;
    std::vector<TimbreInfo> existing_;
    std::vector<std::string> chain_;
    std::string group_;
    bool favorite_ = false;
    juce::TextEditor name_;
    std::vector<std::unique_ptr<KeyButton>> groups_;
    KeyButton favourite_, cancel_, save_;
    juce::String notice_;
    bool noticeIsError_ = false;
};

// Trocar a cadeia (520 px): duas colunas (sai e entra), aviso de plugin ausente e, se a cadeia atual é um timbre
// com alterações, o que se perde. Enter troca, Esc cancela.
class ReplaceChainDialog : public juce::Component {
public:
    // currentName vazio = a cadeia não é um timbre salvo; modified = tem alterações que se perdem.
    // missing: nomes dos plugins que entram e não estão instalados (ou sem arquivo).
    ReplaceChainDialog(const juce::String& trackName, const std::string& currentName, bool modified,
                       const std::vector<std::string>& leaving, const juce::String& enteringName,
                       const std::vector<std::string>& entering, const std::vector<std::string>& missing);
    ~ReplaceChainDialog() override;

    std::function<void()> onSaveFirst;  // "Salvar a atual antes": abre Salvar, e depois troca
    std::function<void()> onReplace;
    std::function<void()> onCancel;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    int shift() const { return wrapped_ ? 16 : 0; }
    bool wrapped_ = false;
    juce::String trackName_, text_, enteringName_, note_;
    std::vector<std::string> leaving_, entering_, missing_;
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
