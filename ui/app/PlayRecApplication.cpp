#include "engine/Backend.h"
#include "ui/app/MainWindow.h"
#include "ui/app/Snapshot.h"
#include "ui/theme/ThemeStore.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace {
class PlayRecApplication : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "PlayRec DAW"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const juce::String& commandLine) override
    {
        const auto snapshotAt = commandLine.indexOf("--snapshot");
        if (snapshotAt >= 0) {
            const auto folder = commandLine.substring(snapshotAt + 10).trim().unquoted();
            setApplicationReturnValue(daw::ui::runSnapshot(juce::File{folder}));
            quit();
            return;
        }
        daw::ui::ThemeStore::instance().loadSaved();
        backend_ = std::make_unique<daw::Backend>();
        window_ = std::make_unique<daw::ui::MainWindow>(*backend_);
        window_->setVisible(true);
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
