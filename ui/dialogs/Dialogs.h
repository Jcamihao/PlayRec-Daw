#pragma once

#include "core/Status.h"
#include "ui/widgets/KeyButton.h"

#include <functional>
#include <memory>

namespace daw::ui {
// Diálogo juce::String::fromUTF8("Salvar as alterações?") (460 px).
class UnsavedDialog : public juce::Component {
public:
    explicit UnsavedDialog(const juce::String& projectName);
    std::function<void()> onSave;
    std::function<void()> onDiscard;
    std::function<void()> onCancel;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    juce::String projectName_;
    KeyButton discard_, cancel_, save_;
};

// Aviso de trabalho longo na thread da janela (460 px): salvar copiando os arquivos do projeto.
class ExportDialog : public juce::Component {
public:
    ExportDialog(const juce::String& fileName, const juce::String& title);
    std::function<void()> onCancel;  // o salvar não cancela: o botão fica desabilitado
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    juce::String fileName_;
    juce::String title_;
    KeyButton cancel_;
};

}  // namespace daw::ui
