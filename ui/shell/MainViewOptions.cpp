#include "ui/shell/MainView.h"

#include "core/PluginFolders.h"
#include "engine/Backend.h"
#include "ui/options/OptionsController.h"
#include "ui/options/PreferencesStore.h"
#include "ui/theme/ThemeStore.h"
#include "ui/update/UpdateWindow.h"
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
                refreshUpdate();
            },
            [this] { announceUpdate(); },
            [this] { return view_.projectOpen && backend_.project().hasUnsavedChanges(); },
            [this](std::function<void()> then) { saveProject(std::move(then), false); },
            [this] {
                const auto path = backend_.project().path();
                return view_.projectOpen && !backend_.project().isUntitled() && path.ok() ? textOf(path.value())
                                                                                          : std::string{};
            },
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

// A verificação automática achou versão nova: a janela abre sozinha uma vez por versão, nunca no meio do trabalho.
void MainView::announceUpdate()
{
    const auto version = updates().fact().version;
    const auto state = backend_.transport().state();
    const bool busy = state.ok() && state.value() != TransportState::stopped;
    if (busy || modal_ != nullptr || version == preferences().updateSeenVersion) {
        return;
    }
    PreferencesStore::instance().update([&version](Preferences& p) { p.updateSeenVersion = version; });
    openUpdate();
}

void MainView::openUpdate()
{
    closePopovers();
    if (updateWindow_ == nullptr) {
        updateWindow_ = std::make_unique<UpdateWindow>();
        updateWindow_->onClose = [this] { closeUpdate(); };
        updateWindow_->onPress = [this](const std::string& button) {
            if (button == "Depois" || button == "Fechar") {
                closeUpdate();
            } else {
                updates().press(button);
            }
        };
        addChildComponent(*updateWindow_);
    }
    updateWindow_->setVisible(true);
    updateWindow_->toFront(false);
    refreshUpdate();
    resized();
    updateWindow_->grabKeyboardFocus();
}

// Fechar só fecha a janela: o download continua.
void MainView::closeUpdate()
{
    if (updateWindow_ != nullptr) {
        updateWindow_->setVisible(false);
        grabKeyboardFocus();
    }
}

void MainView::refreshUpdate()
{
    if (updateWindow_ == nullptr || !updateWindow_->isVisible()) {
        return;
    }
    const auto state = backend_.transport().state();
    update_window::Context context;
    context.installed = DAW_VERSION;
    context.playing = state.ok() && state.value() == TransportState::playing;
    context.recording = state.ok() && state.value() == TransportState::recording;
    context.asking = updates().asking();
    context.projectName = view_.projectName.toStdString();
    if (preferences().installedVersion == DAW_VERSION) {
        context.installedNotes = splitLines(preferences().installedNotes);
    }
    const auto& fact = updates().fact();
    // O relógio chama isto a todo momento: só refaz a janela quando algo mudou.
    const auto key = std::to_string(static_cast<int>(fact.state)) + '|' + std::to_string(fact.percent) + '|'
                     + (context.playing ? "t" : "") + (context.recording ? "g" : "") + (context.asking ? "s" : "");
    if (key != updateKey_) {
        updateKey_ = key;
        updateWindow_->show(context.installed, update_window::screenFor(fact, context));
    }
}

void MainView::showUpdateDemo(const std::string& installed, update_window::Screen screen)
{
    openUpdate();
    updateWindow_->show(installed, std::move(screen));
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
                          [this] { openUpdate(); },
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
    backend_.transport().setRecordQuantise(prefs.recordQuantise);
    backend_.clips().setImportFollowsTempo(prefs.followTempo);
    backend_.session().setAdvanceOnLaunch(prefs.advanceScene);
    startMapping();
    // Depois de instalar uma atualização volta o mesmo projeto.
    const auto reopen = prefs.reopenProject;
    if (!reopen.empty()) {
        PreferencesStore::instance().update([](Preferences& p) { p.reopenProject.clear(); });
    }
    if (!openedFile && (!reopen.empty() || prefs.openLastProject)) {
        const auto& path = reopen.empty() ? preferences().lastProject : reopen;
        const juce::File last{juce::String::fromUTF8(path.c_str())};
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

// Sem desenho do modo de mapa: o mapa vem de mapas.txt (mesmo formato do comando "map save" do console).
void MainView::startMapping()
{
    mapTargets_ = std::make_unique<PortMapTargets>(backend_.transport(), backend_.tracks(), backend_.mixer(),
                                                   backend_.session());
    mapRouter_ = std::make_unique<MapRouter>(*mapTargets_);
    const auto file = ThemeStore::instance().settings().getFile().getSiblingFile("mapas.txt");
    mapRouter_->load(file.loadFileAsString().toStdString());
    backend_.devices().setMidiListener([this](const MidiEvent& event) {
        mapRouter_->setPickup(preferences().pickupWait);
        reportStatus(mapRouter_->midi(event));
    });
}

void MainView::autosave()
{
    const auto now = juce::Time::getMillisecondCounter();
    auto& project = backend_.project();
    // Com uma janela aberta (salvando, exportando) o motor não é incomodado.
    if (!view_.projectOpen || modal_ != nullptr || project.isUntitled() || !project.hasUnsavedChanges()
        || lastCopyMs_ == 0) {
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
    refreshUpdate();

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
