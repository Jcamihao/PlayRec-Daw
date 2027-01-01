#include "engine/Backend.h"
#include "engine/PluginScan.h"
#include "ui/app/MainWindow.h"
#include "ui/app/Snapshot.h"
#include "ui/options/PreferencesStore.h"
#include "ui/splash/Splash.h"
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
        // "Abrir com" ou duplo clique num projeto: o caminho chega na linha de comando.
        const juce::File project{juce::File::isAbsolutePath(commandLine.unquoted()) ? commandLine.unquoted() : juce::String{}};
        const bool opening = project.existsAsFile() && project.hasFileExtension("prc;tracktionedit");
        splash_ = std::make_unique<daw::ui::Splash>(shownProject(opening ? project : juce::File{}));
        splash_->showOnDesktop();
        // Uma etapa por vez, devolvendo o controle entre elas. O motor abre áudio, MIDI e a lista de plugins
        // de uma vez só: esses três sulcos fecham juntos.
        juce::Timer::callAfterDelay(30, [this, project, opening] {
            backend_ = std::make_unique<daw::Backend>();
            if (backend_->devices().status().output.empty()) {
                splash_->setNoAudio();
            }
            splash_->setStage(daw::ui::splash::Stage::project);
            juce::Timer::callAfterDelay(30, [this, project, opening] { openWindow(project, opening); });
        });
    }

    void shutdown() override
    {
        splash_.reset();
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
    // Nome na última etapa da abertura: o do arquivo pedido ou o que as preferências vão reabrir.
    static std::string shownProject(juce::File file)
    {
        const auto& prefs = daw::ui::preferences();
        if (file == juce::File{}) {
            const auto& path = !prefs.reopenProject.empty()  ? prefs.reopenProject
                               : prefs.openLastProject       ? prefs.lastProject
                                                             : std::string{};
            file = juce::File{juce::String::fromUTF8(path.c_str())};
        }
        return file.existsAsFile() ? file.getFileNameWithoutExtension().toStdString() : std::string{};
    }

    void openWindow(const juce::File& project, bool opening)
    {
        window_ = std::make_unique<daw::ui::MainWindow>(*backend_);
        window_->setVisible(true);
        if (opening) {
            window_->openProjectFile(project);
        }
        window_->startUp(opening);
        splash_->toFront(false);
        splash_->finish([this] { return window_ != nullptr && window_->asking(); },
                        [this] { juce::MessageManager::callAsync([this] { splash_.reset(); }); });
    }

    std::unique_ptr<daw::ui::Splash> splash_;
    std::unique_ptr<daw::Backend> backend_;
    std::unique_ptr<daw::ui::MainWindow> window_;
};
}  // namespace

START_JUCE_APPLICATION(PlayRecApplication)
