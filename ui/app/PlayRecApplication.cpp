#include "engine/Backend.h"
#include "engine/PluginScan.h"
#include "ui/app/MainWindow.h"
#include "ui/app/Snapshot.h"
#include "ui/theme/ThemeStore.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace {
class PlayRecApplication : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "PlayRec DAW"; }
    const juce::String getApplicationVersion() override { return DAW_VERSION; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const juce::String& commandLine) override
    {
        // O scan de plugins roda o próprio executável como filho: ele nunca sobe a DAW.
        if (const auto worker = daw::startPluginScanWorker(commandLine.trim().toStdString());
            worker != daw::ScanWorker::notRequested) {
            if (worker == daw::ScanWorker::failed) {
                quit();
            }
            return;
        }
        const auto snapshotAt = commandLine.indexOf("--snapshot");
        if (snapshotAt >= 0) {
            // --sem-audio depois da pasta: nenhum dispositivo de áudio (as cenas saem com o aviso de sem entrada).
            const auto rest = commandLine.substring(snapshotAt + 10);
            const bool openAudio = !rest.contains("--sem-audio");
            const auto folder = rest.replace("--sem-audio", "").trim().unquoted();
            setApplicationReturnValue(daw::ui::runSnapshot(juce::File{folder}, openAudio));
            quit();
            return;
        }
        daw::ui::ThemeStore::instance().loadSaved();
        backend_ = std::make_unique<daw::Backend>();
        window_ = std::make_unique<daw::ui::MainWindow>(*backend_);
        window_->setVisible(true);
        // "Abrir com" ou duplo clique num projeto: o caminho chega na linha de comando.
        const juce::File project{juce::File::isAbsolutePath(commandLine.unquoted()) ? commandLine.unquoted() : juce::String{}};
        const bool opened = project.existsAsFile() && project.hasFileExtension("prc;tracktionedit");
        if (opened) {
            window_->openProjectFile(project);
        }
        window_->startUp(opened);
    }

    void shutdown() override
    {
        window_.reset();  // antes do Backend: a tela usa as portas dele
        backend_.reset();
    }

    void systemRequestedQuit() override
    {
        if (window_ != nullptr) {
            window_->requestQuit();
        } else {
            quit();
        }
    }

    void anotherInstanceStarted(const juce::String&) override {}

private:
    std::unique_ptr<daw::Backend> backend_;
    std::unique_ptr<daw::ui::MainWindow> window_;
};
}  // namespace

START_JUCE_APPLICATION(PlayRecApplication)
