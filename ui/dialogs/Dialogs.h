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

// Diálogo "Exportando WAV" (460 px). A exportação roda na thread da janela: sem barra de progresso real.
class ExportDialog : public juce::Component {
public:
    // Também serve de aviso do salvar, com outro título.
    explicit ExportDialog(const juce::String& fileName, const juce::String& title = "Exportando WAV");
    std::function<void()> onCancel;  // o motor não cancela: o botão fica desabilitado
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    juce::String fileName_;
    juce::String title_;
    KeyButton cancel_;
};

}  // namespace daw::ui
