#pragma once

#include "core/Status.h"
#include "ui/options/OptionsView.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
class Updates;

// Liga a janela Opções ao motor e às preferências. Tudo vale na hora.
class OptionsController {
public:
    struct Host {
        std::function<void(const daw::Status&)> report;
        std::function<std::vector<std::filesystem::path>()> userFolders;  // Lugares do navegador
        std::function<juce::String()> projectName;
        std::function<Updates&()> updates;
        std::function<void()> showUpdate;  // a janela de atualização
        std::function<void()> changed;  // algo que o resto da tela mostra mudou
        std::function<void()> close;
    };

    OptionsController(Backend& backend, Host host);
    ~OptionsController();

    OptionsView& view() { return view_; }
    void open(const std::string& section);  // vazio: a última usada
    void tick();                            // 10 Hz com a janela aberta
    void startScan();                       // pastas do usuário e as das Opções

    // Só o snapshot: fatos de exemplo no lugar do motor.
    void preview(const std::string& section, options::Facts facts);

private:
    void readModels();
    void reload();   // listas caras (dispositivos, plugins)
    void refresh();  // o que muda sozinho, e a tela
    void act(const options::Row& row, int arg, const juce::String& text);
    void actAudio(const options::Row& row, int arg);
    void chooseFolder(const juce::String& title, std::function<void(const std::string&)> picked);
    void testOutput();
    void copyData();

    Backend& backend_;
    Host host_;
    OptionsView view_;
    options::Facts facts_;
    std::string section_ = "audio";
    std::string wantedOutput_;  // o dispositivo que estava em uso: sumindo, vira o aviso
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::uint32 copiedAt_ = 0;
    bool wasScanning_ = false;
    bool previewing_ = false;

    JUCE_DECLARE_WEAK_REFERENCEABLE(OptionsController)
};
}  // namespace daw::ui
