#pragma once

#include "core/Status.h"
#include "ui/widgets/KeyButton.h"

#include <functional>
#include <memory>
#include <set>
#include <vector>

namespace daw {
class Backend;
}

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

// Diálogo juce::String::fromUTF8("Áudio e MIDI") (560 px): saída, entrada e entradas MIDI.
class DevicesDialog : public juce::Component {
public:
    DevicesDialog(Backend& backend, std::function<void(const daw::Status&)> onStatus);
    ~DevicesDialog() override;
    std::function<void()> onDone;

    void paint(juce::Graphics& g) override;
    void resized() override;

    class ComboField;
    class MidiToggle;

private:
    void build();
    void chooseDriver();
    void configureDriver();
    void chooseOutput();
    void chooseInput();
    void toggleMidi(const juce::String& name);

    Backend& backend_;
    std::function<void(const daw::Status&)> onStatus_;
    juce::StringArray outputs_, inputs_, midis_;
    juce::String driverChoice_, outputChoice_, inputChoice_;
    juce::StringArray channels_;  // canais de entrada que o driver informa
    std::set<juce::String> midiOn_;
    std::unique_ptr<KeyButton> close_, panel_;
    std::unique_ptr<ComboField> driverCombo_, outputCombo_, inputCombo_;
    std::vector<std::unique_ptr<MidiToggle>> midiToggles_;
    std::unique_ptr<KeyButton> done_;
};
}  // namespace daw::ui
