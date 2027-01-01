#include "ui/shell/MainView.h"

#include "core/PluginFolders.h"
#include "engine/Backend.h"
#include "ui/options/OptionsController.h"
#include "ui/options/PreferencesStore.h"
#include "ui/update/Updates.h"

#include <algorithm>

// Janela Opções, atualização e o que as preferências fazem sozinhas (MainView).
namespace daw::ui {
namespace {
juce::String today()
{
    return juce::Time::getCurrentTime().formatted("%Y-%m-%d");
}

std::string textOf(const std::filesystem::path& path)
{
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}
}  // namespace

Updates& MainView::updates()
{
    if (updates_ == nullptr) {
        updates_ = std::make_unique<Updates>(Updates::Host{
            [this] {
                const auto state = backend_.transport().state();
                return state.ok() && (state.value() == TransportState::playing || state.value() == TransportState::recording);
            },
            [this] {
                if (options_ != nullptr && options_->view().isVisible()) {
                    options_->tick();
                }
            },
            [this] {
                toast_.onAction = [this] { openOptions("sobre"); };
                toast_.show(juce::String::fromUTF8("Há uma versão nova"),
                            juce::String::fromUTF8("Baixe quando quiser em Opções, Sobre."), "Ver", {}, false);
                resized();
            },
            [this](std::function<void()> action) { runIfSaved(std::move(action)); },
            [this] {
                if (onQuitAllowed) {
                    onQuitAllowed();
                }
            },
            [this](const juce::String& title, const juce::String& detail, bool alert) {
                toast_.onAction = {};
                toast_.show(title, detail, {}, {}, alert);
                resized();
            }});
    }
    return *updates_;
}

void MainView::checkForUpdates(bool manual)
{
    if (manual) {
        openOptions("sobre");
    }
    PreferencesStore::instance().update([](Preferences& p) { p.lastUpdateCheck = today().toStdString(); });
    updates().check(manual);
}

OptionsController& MainView::options()
{
    if (options_ == nullptr) {
        options_ = std::make_unique<OptionsController>(
            backend_, OptionsController::Host{
                          [this](const daw::Status& status) { reportStatus(status); },
                          [this] { return navigator_.data().userFolders(); },
                          [this] { return view_.projectOpen ? view_.projectName : juce::String{}; },
                          [this]() -> Updates& { return updates(); },
                          [this] {
                              central_.timeline().refresh();
                              refresh();
                              repaint();
                          },
                          [this] { closeOptions(); }});
        addChildComponent(options_->view());
    }
    return *options_;
}

void MainView::openOptions(const std::string& section)
{
    closePopovers();
    auto& controller = options();
    controller.open(section);
    controller.view().setVisible(true);
    controller.view().toFront(false);
    resized();
    controller.view().grabKeyboardFocus();
}

void MainView::showOptionsDemo(const std::string& section, options::Facts facts, const std::string& openList)
{
    auto& controller = options();
    controller.view().setVisible(true);
    controller.view().toFront(false);
    controller.preview(section, std::move(facts));
    resized();
    if (!openList.empty()) {
        controller.view().openList(openList);
    }
}

void MainView::closeOptions()
{
    if (options_ != nullptr) {
        options_->view().setVisible(false);
        grabKeyboardFocus();
    }
}

void MainView::startUp(bool openedFile)
{
    const auto& prefs = preferences();
    juce::Desktop::getInstance().setGlobalScaleFactor(static_cast<float>(prefs.interfaceScale) / 100.0f);
    backend_.clips().setEdgeFade(prefs.edgeFade);
    backend_.devices().setRecordBits(prefs.recordBits);
    if (!openedFile && prefs.openLastProject) {
        const juce::File last{juce::String::fromUTF8(prefs.lastProject.c_str())};
        if (last.existsAsFile()) {
            openProjectFile(last);
        }
    }
    // DAW_NO_AUDIO: execução de teste, sem varrer plugins nem rede.
    if (juce::SystemStats::getEnvironmentVariable("DAW_NO_AUDIO", {}).isNotEmpty()) {
        return;
    }
    if (prefs.scanOnStart) {
        options().startScan();
        scanWasRunning_ = true;
    }
    if (prefs.checkUpdatesOnStart && juce::String{prefs.lastUpdateCheck} != today()) {
        checkForUpdates(false);
    }
}

void MainView::autosave()
{
    const auto now = juce::Time::getMillisecondCounter();
    auto& project = backend_.project();
    if (!view_.projectOpen || project.isUntitled() || !project.hasUnsavedChanges() || lastCopyMs_ == 0) {
        lastCopyMs_ = now;  // o prazo conta a partir da primeira mudança
        return;
    }
    const auto state = backend_.transport().state();
    const bool recording = state.ok() && state.value() == TransportState::recording;
    if (!autosaveDue(preferences().autosaveMinutes, (now - lastCopyMs_) / 1000.0, true, recording)) {
        return;
    }
    lastCopyMs_ = now;
    const auto path = project.path();
    if (!path.ok()) {
        return;
    }
    const juce::File file{juce::String::fromUTF8(textOf(path.value()).c_str())};
    const auto folder = file.getParentDirectory().getChildFile(juce::String::fromUTF8(autosaveFolderName));
    const auto stem = file.getFileNameWithoutExtension().toStdString();
    const auto name = autosaveName(stem, juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S").toStdString(),
                                   file.getFileExtension().toStdString());
    const auto target = folder.getChildFile(juce::String::fromUTF8(name.c_str())).getFullPathName().toStdString();
    const auto status = project.saveCopy(std::filesystem::path{std::u8string{target.begin(), target.end()}});
    if (!status.ok()) {
        reportStatus(status);
        return;
    }
    std::vector<std::string> names;
    for (const auto& copy : folder.findChildFiles(juce::File::findFiles, false)) {
        names.push_back(copy.getFileName().toStdString());
    }
    for (const auto& old : autosavePrune(std::move(names), stem)) {
        folder.getChildFile(juce::String::fromUTF8(old.c_str())).deleteFile();
    }
}

void MainView::optionsTick()
{
    autosave();

    // o último projeto salvo ou aberto, para "Ao abrir o app"
    if (view_.projectOpen && !backend_.project().isUntitled()) {
        if (const auto path = backend_.project().path(); path.ok() && textOf(path.value()) != preferences().lastProject) {
            PreferencesStore::instance().update([&](Preferences& p) { p.lastProject = textOf(path.value()); });
        }
    }

    const auto selected = central_.timeline().selectedTrack();
    if (preferences().hideOtherPluginWindows && selected && selected != windowsTrack_) {
        windowsTrack_ = selected;
        backend_.plugins().showOnlyTrackWindows(*selected);
    }

    const bool open = options_ != nullptr && options_->view().isVisible();
    const bool scanning = backend_.plugins().scanProgress().running;
    if (scanWasRunning_ && !scanning) {
        navigator_.reload();
        if (!open) {
            const auto text = scanSummary(backend_.plugins().known().size(), navigator_.data().vst2Folders());
            toast_.onAction = {};
            toast_.show("Scan de plugins", juce::String::fromUTF8(text.c_str()), {}, {}, false);
            resized();
        }
    }
    scanWasRunning_ = scanning;
    if (open) {
        options_->tick();
    }
}
}  // namespace daw::ui
