#include "ui/shell/MainView.h"

#include "core/Bpm.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <filesystem>

namespace daw::ui {
namespace {
constexpr int kTitleHeight = 24;
constexpr int kBarHeight = 40;
constexpr int kCompactWidth = 1440;
constexpr int kErrorWidth = 640;
constexpr int kErrorHeight = 54;
constexpr int kErrorBottom = 336;
constexpr int kPopoverX = 76;
constexpr int kPopoverY = 25;
constexpr double kTapResetMs = 2000.0;
constexpr size_t kTapHistory = 5;
constexpr int kTickHz = 10;
const juce::String kNoInputText{juce::String::fromUTF8("Sem entrada de áudio. Conecte a interface ou escolha outra entrada.")};
const juce::String kErrorPreview{juce::String::fromUTF8("Não deu para importar guitarra_take3.wav. O arquivo está corrompido.")};

std::filesystem::path toPath(const juce::File& file)
{
    const auto utf8 = file.getFullPathName().toStdString();
    return std::filesystem::path{std::u8string{utf8.begin(), utf8.end()}};
}

bool isInside(juce::Component& area, const juce::Component* target)
{
    return target != nullptr && (target == &area || area.isParentOf(target));
}

MenuRow row(int id, const juce::String& label, const juce::String& detail = {}, bool enabled = true, bool primary = false)
{
    MenuRow item;
    item.id = id;
    item.label = label;
    item.detail = detail;
    item.enabled = enabled;
    item.primary = primary;
    return item;
}

MenuRow divider()
{
    MenuRow item;
    item.divider = true;
    return item;
}

constexpr int kSaveFlags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                           juce::FileBrowserComponent::warnAboutOverwriting;
constexpr int kOpenFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
}  // namespace

MainView::MainView(Backend& backend) : backend_(backend)
{
    setWantsKeyboardFocus(true);
    addMouseListener(this, true);
    ThemeStore::instance().addChangeListener(this);

    title_.onMenu = [this] { toggleProjectMenu(); };
    title_.onMinimise = [this] {
        if (auto* window = dynamic_cast<juce::ResizableWindow*>(getTopLevelComponent())) {
            window->setMinimised(true);
        }
    };
    title_.onMaximise = [this] {
        if (auto* window = dynamic_cast<juce::ResizableWindow*>(getTopLevelComponent())) {
            window->setFullScreen(!window->isFullScreen());
        }
    };
    title_.onClose = [this] { requestQuit(); };

    bar_.onAction = [this](TransportBar::Action action) { handleAction(action); };

    statusBanner_.setMessage(kNoInputText);
    statusBanner_.setActionText("Escolher entrada");
    statusBanner_.onAction = [this] { openDevices(); };
    statusBanner_.onClose = [this] {
        noInputDismissed_ = true;
        statusBanner_.setVisible(false);
        resized();
    };
    errorBanner_.onClose = [this] { errorBanner_.setVisible(false); };

    projectMenu_.onPick = [this](int id) { onMenuPick(id); };
    themePicker_.onClose = [this] { closePopovers(); };

    addAndMakeVisible(title_);
    addAndMakeVisible(bar_);
    addAndMakeVisible(statusBanner_);
    addAndMakeVisible(central_);
    addAndMakeVisible(errorBanner_);
    addAndMakeVisible(projectMenu_);
    addAndMakeVisible(themePicker_);
    addAndMakeVisible(scrim_);
    projectMenu_.setVisible(false);
    themePicker_.setVisible(false);
    scrim_.setVisible(false);
    statusBanner_.setVisible(false);
    errorBanner_.setVisible(false);
    refresh(true);
}

MainView::~MainView()
{
    stopTimer();
    ThemeStore::instance().removeChangeListener(this);
}

void MainView::start()
{
    startTimerHz(kTickHz);
    refresh(true);
    grabKeyboardFocus();
}

void MainView::paint(juce::Graphics& g)
{
    g.fillAll(token("fundo"));
}

void MainView::changeListenerCallback(juce::ChangeBroadcaster*)
{
    themePicker_.refresh();
    repaint();
}

void MainView::timerCallback()
{
    retired_.clear();
    refresh(ticks_++ % kTickHz == 0);
}

void MainView::refresh(bool checkDevices)
{
    view_ = readTransportView(backend_);
    title_.setProject(view_.projectName, view_.unsaved && view_.projectOpen);
    title_.setMenuOpen(projectMenuOpen_);
    bar_.update(view_, timelineView_);
    central_.setView(timelineView_ ? "Timeline" : "Session", view_.projectOpen);

    if (checkDevices) {
        noInput_ = forcedNoInput_ || !hasInputDevice();
    }
    const bool showStatus = noInput_ && !noInputDismissed_;
    if (showStatus != statusBanner_.isVisible()) {
        statusBanner_.setVisible(showStatus);
        resized();
    }
}

bool MainView::hasInputDevice()
{
    const auto devices = backend_.devices().list();
    if (!devices.ok()) {
        return false;
    }
    for (const auto& device : devices.value()) {
        if (device.input && !device.midi) {
            return true;
        }
    }
    return false;
}

void MainView::reportStatus(const daw::Status& status)
{
    if (status.ok()) {
        return;
    }
    errorBanner_.setMessage(juce::String{status.error().message});
    errorBanner_.setVisible(true);
    repaint();
}

void MainView::resized()
{
    const int w = getWidth();
    const int h = getHeight();
    title_.setBounds(0, 0, w, kTitleHeight);
    bar_.setBounds(0, kTitleHeight, w, kBarHeight);
    bar_.setCompact(w < kCompactWidth);

    int top = kTitleHeight + kBarHeight;
    if (statusBanner_.isVisible()) {
        statusBanner_.setBounds(0, top, w, statusBanner_.preferredHeight());
        top += statusBanner_.preferredHeight();
    }
    central_.setBounds(0, top, w, h - top);
    errorBanner_.setBounds((w - kErrorWidth) / 2, h - kErrorBottom - kErrorHeight, kErrorWidth, kErrorHeight);
    projectMenu_.setTopLeftPosition(kPopoverX, kPopoverY);
    themePicker_.setBounds(kPopoverX, kPopoverY, ThemePicker::kWidth, themePicker_.preferredHeight());
    scrim_.setBounds(getLocalBounds());
    if (modal_ != nullptr) {
        modal_->setBounds(juce::Rectangle<int>{modal_->getWidth(), modal_->getHeight()}.withCentre(getLocalBounds().getCentre()));
    }
}

bool MainView::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey) {
        closePopovers();
        closeModal();
        return true;
    }
    if (modal_ != nullptr) {
        return false;
    }
    const auto modifiers = key.getModifiers();
    if (key == juce::KeyPress::spaceKey) {
        handleAction(view_.state == TransportState::stopped ? TransportBar::Action::play : TransportBar::Action::stop);
        return true;
    }
    if (!modifiers.isCtrlDown()) {
        return false;
    }
    const auto letter = juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(key.getKeyCode()));
    switch (letter) {
        case 'N': requestNew(); return true;
        case 'O': requestOpen(); return true;
        case 'S': saveProject(); refresh(false); return true;
        case 'Z':
            if (modifiers.isShiftDown()) {
                handleAction(TransportBar::Action::redo);
            } else {
                handleAction(TransportBar::Action::undo);
            }
            return true;
        case 'Y': handleAction(TransportBar::Action::redo); return true;
        default: break;
    }
    return false;
}

void MainView::mouseDown(const juce::MouseEvent& e)
{
    if (!projectMenuOpen_ && !themesOpen_) {
        return;
    }
    const auto* target = e.eventComponent;
    if (isInside(projectMenu_, target) || isInside(themePicker_, target) || isInside(title_, target)) {
        return;
    }
    closePopovers();
}

void MainView::handleAction(TransportBar::Action action)
{
    auto& transport = backend_.transport();
    switch (action) {
        case TransportBar::Action::play: reportStatus(transport.play()); break;
        case TransportBar::Action::stop: reportStatus(transport.stop()); break;
        case TransportBar::Action::record: reportStatus(transport.record()); break;
        case TransportBar::Action::undo: reportStatus(backend_.history().undo()); break;
        case TransportBar::Action::redo: reportStatus(backend_.history().redo()); break;
        case TransportBar::Action::metronome: reportStatus(transport.setMetronome(!view_.metronome)); break;
        case TransportBar::Action::countIn: {
            CountIn next = CountIn::oneBar;
            if (view_.countIn == CountIn::oneBar) {
                next = CountIn::twoBars;
            } else if (view_.countIn == CountIn::twoBars) {
                next = CountIn::off;
            }
            reportStatus(transport.setCountIn(next));
            break;
        }
        case TransportBar::Action::loop: reportStatus(transport.setLoopEnabled(!view_.loop.enabled)); break;
        case TransportBar::Action::tap: tapTempo(); break;
        case TransportBar::Action::exportWav: chooseExportPath(); break;
        case TransportBar::Action::devices: openDevices(); break;
        case TransportBar::Action::timeline: timelineView_ = true; break;
        case TransportBar::Action::session: timelineView_ = false; break;
    }
    refresh(false);
}

void MainView::tapTempo()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (!taps_.empty() && now - taps_.back() > kTapResetMs) {
        taps_.clear();
    }
    taps_.push_back(now);
    if (taps_.size() > kTapHistory) {
        taps_.erase(taps_.begin());
    }
    if (taps_.size() < 2) {
        return;
    }
    double total = 0.0;
    for (size_t i = 1; i < taps_.size(); ++i) {
        total += taps_[i] - taps_[i - 1];
    }
    const double average = total / static_cast<double>(taps_.size() - 1);
    if (const auto bpm = Bpm::from(60000.0 / average)) {
        reportStatus(backend_.transport().setTempo(*bpm));
    }
}

void MainView::toggleProjectMenu()
{
    if (projectMenuOpen_) {
        closePopovers();
    } else {
        openProjectMenu();
    }
}

void MainView::openProjectMenu()
{
    closePopovers();
    projectMenuOpen_ = true;
    projectMenu_.setRows({
        row(1, "Novo projeto", "Ctrl+N"),
        row(2, "Abrir projeto", "Ctrl+O"),
        row(3, "Salvar", "Ctrl+S", view_.projectOpen, true),
        divider(),
        row(4, juce::String::fromUTF8("Áudio e MIDI")),
        row(5, "Tema", ThemeStore::instance().current().name()),
    });
    projectMenu_.setTopLeftPosition(kPopoverX, kPopoverY);
    projectMenu_.setVisible(true);
    title_.setMenuOpen(true);
    repaint();
}

void MainView::onMenuPick(int id)
{
    closePopovers();
    switch (id) {
        case 1: requestNew(); break;
        case 2: requestOpen(); break;
        case 3: saveProject(); refresh(false); break;
        case 4: openDevices(); break;
        case 5: openThemePicker(); break;
        default: break;
    }
}

void MainView::openThemePicker()
{
    closePopovers();
    themesOpen_ = true;
    themePicker_.refresh();
    themePicker_.setVisible(true);
    title_.setMenuOpen(true);
    repaint();
}

void MainView::closePopovers()
{
    projectMenuOpen_ = false;
    themesOpen_ = false;
    projectMenu_.setVisible(false);
    themePicker_.setVisible(false);
    title_.setMenuOpen(false);
    repaint();
}

void MainView::requestNew()
{
    runIfSaved([this] { chooseNewPath(); });
}

void MainView::chooseNewPath()
{
    chooser_ = std::make_unique<juce::FileChooser>("Novo projeto", juce::File{}, "*.tracktionedit", true);
    chooser_->launchAsync(kSaveFlags, [this](const juce::FileChooser& chosen) {
        auto file = chosen.getResult();
        if (file == juce::File{}) {
            return;
        }
        if (!file.hasFileExtension(".tracktionedit")) {
            file = file.withFileExtension(".tracktionedit");
        }
        reportStatus(backend_.project().create(toPath(file)));
        refresh(false);
    });
}

void MainView::requestOpen()
{
    runIfSaved([this] { chooseOpenPath(); });
}

void MainView::chooseOpenPath()
{
    chooser_ = std::make_unique<juce::FileChooser>("Abrir projeto", juce::File{}, "*.tracktionedit", true);
    chooser_->launchAsync(kOpenFlags, [this](const juce::FileChooser& chosen) {
        const auto file = chosen.getResult();
        if (file == juce::File{}) {
            return;
        }
        reportStatus(backend_.project().open(toPath(file)));
        refresh(false);
    });
}

bool MainView::saveProject()
{
    const auto status = backend_.project().save();
    reportStatus(status);
    return status.ok();
}

void MainView::runIfSaved(std::function<void()> action)
{
    if (!backend_.project().hasUnsavedChanges()) {
        action();
        return;
    }
    showUnsaved(std::move(action));
}

void MainView::showUnsaved(std::function<void()> action)
{
    auto dialog = std::make_unique<UnsavedDialog>(view_.projectName);
    dialog->onSave = [this, action] {
        closeModal();
        if (saveProject()) {
            action();
        }
        refresh(false);
    };
    dialog->onDiscard = [this, action] {
        closeModal();
        action();
    };
    dialog->onCancel = [this] { closeModal(); };
    showModal(std::move(dialog));
}

void MainView::requestQuit()
{
    runIfSaved([this] {
        if (onQuitAllowed) {
            onQuitAllowed();
        }
    });
}

void MainView::chooseExportPath()
{
    if (!view_.projectOpen) {
        return;
    }
    chooser_ = std::make_unique<juce::FileChooser>("Exportar WAV", juce::File{}, "*.wav", true);
    chooser_->launchAsync(kSaveFlags, [this](const juce::FileChooser& chosen) {
        auto file = chosen.getResult();
        if (file == juce::File{}) {
            return;
        }
        if (!file.hasFileExtension(".wav")) {
            file = file.withFileExtension(".wav");
        }
        startExport(file);
    });
}

void MainView::startExport(const juce::File& file)
{
    showModal(std::make_unique<ExportDialog>(file.getFileName()));
    // A janela desenha o diálogo antes de a exportação travar a thread.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<MainView>{this}, file] {
        if (safe == nullptr) {
            return;
        }
        const auto status = safe->backend_.exporter().exportWav(toPath(file));
        safe->closeModal();
        safe->reportStatus(status);
        safe->refresh(false);
    });
}

void MainView::openDevices()
{
    closePopovers();
    auto dialog = std::make_unique<DevicesDialog>(backend_, [this](const daw::Status& status) { reportStatus(status); });
    dialog->onDone = [this] { closeModal(); };
    showModal(std::move(dialog));
}

void MainView::showModal(std::unique_ptr<juce::Component> component)
{
    closePopovers();
    if (modal_ != nullptr) {
        removeChildComponent(modal_.get());
        retired_.push_back(std::move(modal_));
    }
    modal_ = std::move(component);
    scrim_.setVisible(true);
    addAndMakeVisible(*modal_);
    modal_->toFront(false);
    resized();
    grabKeyboardFocus();
}

void MainView::closeModal()
{
    if (modal_ != nullptr) {
        removeChildComponent(modal_.get());
        retired_.push_back(std::move(modal_));
    }
    scrim_.setVisible(false);
    resized();
    repaint();
}

void MainView::applyPreview(Preview preview)
{
    refresh(true);
    switch (preview) {
        case Preview::none: break;
        case Preview::menu: openProjectMenu(); break;
        case Preview::unsaved: showUnsaved([] {}); break;
        case Preview::devices: openDevices(); break;
        case Preview::theme: openThemePicker(); break;
        case Preview::exporting: showModal(std::make_unique<ExportDialog>(juce::String::fromUTF8("Estrada à noite.wav"))); break;
        case Preview::error:
            errorBanner_.setMessage(kErrorPreview);
            errorBanner_.setVisible(true);
            break;
        case Preview::noInput:
            forcedNoInput_ = true;
            refresh(true);
            break;
    }
    resized();
}
}  // namespace daw::ui
