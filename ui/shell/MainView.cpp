#include "ui/shell/MainView.h"

#include "ui/fx/amp/AmpWindow.h"

#include "ui/chain/ChainView.h"
#include "ui/session/SessionView.h"
#include "ui/timeline/TimelineView.h"

#include "core/Bpm.h"
#include "engine/Backend.h"
#include "ui/chain/ChainView.h"
#include "core/ports/ITracks.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>
#include <filesystem>

namespace daw::ui {
namespace {
constexpr int kCentreMin = 480;  // o navegador aberto nunca come mais que isto da largura da janela
constexpr int kTitleHeight = 24;
constexpr int kBarHeight = 40;
constexpr int kCompactWidth = 1600;  // abaixo disto somem os rótulos longos (tokens.css)
constexpr int kErrorWidth = 640;
constexpr int kErrorHeight = 54;
constexpr int kErrorBottom = 336;
constexpr int kPopoverX = 150;
constexpr int kPopoverY = 25;
constexpr double kTapResetMs = 2000.0;
constexpr size_t kTapHistory = 5;
constexpr int kTickHz = 10;
constexpr double kDefaultLoopBeats = 16.0;  // 4 compassos, como no mockup vazio
constexpr int kPaintBeforeExportMs = 100;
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

constexpr int kSaveFlags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting;
constexpr int kOpenFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
}  // namespace

MainView::MainView(Backend& backend) : backend_(backend)
{
    setWantsKeyboardFocus(true);
    addMouseListener(this, true);
    ThemeStore::instance().addChangeListener(this);
    applyThemeColours();

    title_.onMenu = [this] { toggleProjectMenu(); };
    title_.onMinimise = [this] {
        if (auto* window = dynamic_cast<juce::ResizableWindow*>(getTopLevelComponent())) {
            window->setMinimised(true);
        }
    };
    title_.onMaximise = [this] {
        if (auto* window = dynamic_cast<juce::ResizableWindow*>(getTopLevelComponent())) {
            // Sem barra nativa, o setFullScreen do JUCE cobre o monitor inteiro e a barra de tarefas fica por cima:
            // maximizar é ocupar a área útil do monitor onde a janela está.
            const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());
            if (display == nullptr) {
                return;
            }
            const auto area = display->userArea;
            if (window->getBounds() != area) {
                restoreBounds_ = window->getBounds();
                window->setBounds(area);
            } else {
                window->setBounds(restoreBounds_.isEmpty()
                                      ? area.withSizeKeepingCentre(area.getWidth() * 4 / 5, area.getHeight() * 4 / 5)
                                      : restoreBounds_);
            }
        }
    };
    title_.onClose = [this] { requestQuit(); };

    central_.timeline().onStatus = [this](const daw::Status& status) { reportStatus(status); };
    panel_.onStatus = [this](const daw::Status& status) { reportStatus(status); };
    panel_.onToggle = [this] { togglePanel(); };
    panel_.onDevices = [this] { openDevices(); };
    panel_.onFull = [this] { setMixerFull(!mixerFull_); };
    panel_.onChanged = [this] { refresh(); };
    panel_.onAddTrack = [this](daw::TrackKind kind) { addTrack(kind); };
    panel_.onOpenEffect = [this](Id effect) { openEffect(effect); };
    panel_.setInstrumentController(&instrumentController_);
    panel_.onInstrumentMenu = [this](Id track, juce::Component& source, juce::Point<int> at) {
        showInstrumentMenu(track, getLocalPoint(&source, at));
    };
    central_.timeline().instrumentLoad = [this](Id track) { return instrumentController_.loadOn(track); };
    central_.timeline().onInstrumentMenu = [this](Id track, juce::Point<int> at) {
        showInstrumentMenu(track, getLocalPoint(&central_.timeline(), at));
    };
    central_.timeline().onShowChain = [this](Id) {
        closeEffect();
        panel_.showPlugins(true);
        resized();
    };
    instrumentController_.onChanged = [this] {
        refresh();
        central_.timeline().refresh();
        panel_.refreshChain();
    };
    instrumentController_.onNotice = [this](const InstrumentNotice& notice) {
        const auto text = [](const std::string& value) { return juce::String::fromUTF8(value.c_str()); };
        toast_.onAction = [this, action = notice.action] {
            instrumentController_.runNotice(action);
            refresh();
        };
        toast_.show(text(notice.title), text(notice.detail), text(notice.button), text(notice.shortcut), notice.alert);
        resized();
    };
    instrumentController_.onError = [this](const std::string& message) { reportStatus(daw::Error{message}); };
    instrumentController_.onPlaced = [this] {
        closeEffect();
        if (!mixerFull_) {
            panel_.showPlugins(true);
        }
    };
    panel_.onAddEffect = [this](Id track, juce::Component& source, juce::Rectangle<int> area) {
        showAddEffect(track, source, area);
    };
    panel_.onShowEffects = [this](Id track, juce::Component& source, juce::Rectangle<int> area) {
        showEffectList(track, source, area);
    };
    bar_.onAction = [this](TransportBar::Action action) { handleAction(action); };
    bar_.onTempo = [this](double value) {
        if (const auto bpm = Bpm::from(value)) {
            reportStatus(backend_.transport().setTempo(*bpm));
        } else {
            reportStatus(daw::Error{"BPM deve ficar entre 20 e 300"});
        }
        refresh();
    };

    statusBanner_.setMessage(kNoInputText);
    statusBanner_.setActionText("Escolher entrada");
    statusBanner_.onAction = [this] { openDevices(); };
    statusBanner_.onClose = [this] {
        noInputDismissed_ = true;
        statusBanner_.setVisible(false);
        resized();
    };
    errorBanner_.onClose = [this] { errorBanner_.setVisible(false); };

    navigator_.onToggle = [this] { setNavigatorOpen(!navigatorOpen()); };
    navWidth_ = std::clamp(ThemeStore::instance().layoutWidth("navegador-largura", Navigator::kWidth), Navigator::kMinWidth,
                           Navigator::kMaxWidth);
    navigator_.onResize = [this](int width) { setNavigatorWidth(width, false); };
    navigator_.onResizeEnd = [this] { setNavigatorWidth(navWidth_, true); };
    navigator_.onResetWidth = [this] { setNavigatorWidth(Navigator::kWidth, true); };
    projectMenu_.onPick = [this](int id) { onMenuPick(id); };
    themePicker_.onClose = [this] { closePopovers(); };

    addAndMakeVisible(title_);
    addAndMakeVisible(bar_);
    addAndMakeVisible(statusBanner_);
    addAndMakeVisible(navigator_);
    addAndMakeVisible(central_);
    addAndMakeVisible(panel_);
    addAndMakeVisible(errorBanner_);
    addChildComponent(toast_);
    addChildComponent(dragTag_);
    navigator_.plugins = [this] { return backend_.plugins().known(); };
    navigator_.onPlaceInstrument = [this](const InstrumentChoice& choice) { placeInstrument(choice); };
    navigator_.onCreateTrack = [this](const InstrumentChoice& choice) { createInstrumentTrack(choice); };
    navigator_.onDragInstrument = [this](const InstrumentChoice& choice, juce::Point<int> screen, bool released) {
        dragInstrument(choice, screen, released);
    };
    addAndMakeVisible(projectMenu_);
    addAndMakeVisible(themePicker_);
    addAndMakeVisible(scrim_);
    projectMenu_.setVisible(false);
    themePicker_.setVisible(false);
    scrim_.setVisible(false);
    statusBanner_.setVisible(false);
    errorBanner_.setVisible(false);
    refresh();
}

MainView::~MainView()
{
    stopTimer();
    setLookAndFeel(nullptr);
    ThemeStore::instance().removeChangeListener(this);
}

void MainView::start()
{
    startTimerHz(kTickHz);
    newProject();  // o app sempre abre com um projeto vazio
    grabKeyboardFocus();
}

void MainView::paint(juce::Graphics& g)
{
    g.fillAll(token("fundo"));
}

void MainView::changeListenerCallback(juce::ChangeBroadcaster*)
{
    themePicker_.refresh();
    applyThemeColours();
    repaint();
}

// Menus do JUCE (listas de dispositivos) com as cores do tema.
void MainView::applyThemeColours()
{
    lookAndFeel_.setColour(juce::PopupMenu::backgroundColourId, token("superficie-2"));
    lookAndFeel_.setColour(juce::PopupMenu::textColourId, token("texto"));
    lookAndFeel_.setColour(juce::PopupMenu::highlightedBackgroundColourId, token("controle-ativo"));
    lookAndFeel_.setColour(juce::PopupMenu::highlightedTextColourId, token("texto"));
    lookAndFeel_.setColour(juce::TooltipWindow::backgroundColourId, token("superficie-2"));
    lookAndFeel_.setColour(juce::TooltipWindow::textColourId, token("texto"));
    lookAndFeel_.setColour(juce::TooltipWindow::outlineColourId, token("borda"));
    setLookAndFeel(&lookAndFeel_);
}

void MainView::setSmallScreen(bool small)
{
    if (small != smallScreen_) {
        smallScreen_ = small;
        resized();
    }
}

void MainView::setNavigatorOpen(bool open)
{
    navigatorChoice_ = open;
    resized();
}

void MainView::setNavigatorWidth(int width, bool persist)
{
    navWidth_ = std::clamp(width, Navigator::kMinWidth, Navigator::kMaxWidth);
    if (persist) {
        ThemeStore::instance().setLayoutWidth("navegador-largura", navWidth_);
        ThemeStore::instance().saveSettings();
    }
    resized();
}

void MainView::setTimelineHeaderWidth(int width)
{
    central_.timeline().setHeaderWidth(static_cast<float>(width), false);
}

void MainView::timerCallback()
{
    retired_.clear();
    refresh();
}

void MainView::refresh()
{
    view_ = readTransportView(backend_);
    title_.setProject(view_.projectName, view_.unsaved && view_.projectOpen);
    title_.setMenuOpen(projectMenuOpen_);
    bar_.setNavigatorOpen(navigatorOpen());
    bar_.setPanelOpen(sessionShown() ? sessionPanelOpen_ : panelOpen_);
    bar_.setMixerFull(mixerFull_);
    bar_.update(view_, timelineView_);
    panel_.refresh(view_.hasInput);
    central_.setView(timelineView_ ? "Timeline" : "Session", view_.projectOpen);

    const bool showStatus = (forcedNoInput_ || !view_.hasInput) && !noInputDismissed_;
    if (showStatus != statusBanner_.isVisible()) {
        statusBanner_.setVisible(showStatus);
        resized();
    }
}

bool MainView::openInstrument(Id instrument)
{
    const auto tracks = backend_.tracks().list();
    if (!tracks.ok()) {
        return false;
    }
    for (const auto& track : tracks.value()) {
        if (backend_.instruments().on(track.id) != instrument) {
            continue;
        }
        closeEffect();
        instrumentWindow_ = makeInstrumentView(backend_, instrument, true);
        if (!instrumentWindow_) {
            return false;
        }
        const auto tag = trackTagOf(backend_, track.id);
        instrumentWindow_->setTrack((tag.number > 0 ? juce::String{tag.number} + " " : juce::String{}) + tag.name, tag.fill,
                                    tag.ink);
        instrumentWindow_->onStatus = [this](const daw::Status& status) { reportStatus(status); };
        instrumentWindow_->onChanged = [this] { refresh(); };
        instrumentWindow_->onClose = [this] { closeEffect(); };
        addAndMakeVisible(*instrumentWindow_);
        instrumentWindow_->setCentrePosition(getLocalBounds().getCentre());
        instrumentWindow_->refresh();
        instrumentWindow_->grabKeyboardFocus();
        return true;
    }
    return false;
}

void MainView::openEffect(Id effect)
{
    const auto tracks = backend_.tracks().list();
    if (!tracks.ok() || openInstrument(effect)) {
        return;
    }
    for (const auto& track : tracks.value()) {
        const auto effects = backend_.effects().list(track.id);
        if (!effects.ok()) {
            continue;
        }
        for (const auto& info : effects.value()) {
            const auto* spec = fx::specOf(info.kind);
            if (info.id != effect || spec == nullptr) {
                continue;
            }
            closeEffect();
            if (spec->graph == fx::Graph::amp) {
                effectWindow_ = std::make_unique<AmpWindow>(backend_, effect, *spec);
            } else {
                effectWindow_ = std::make_unique<FxView>(backend_, effect, *spec, true);
            }
            const auto tag = trackTagOf(backend_, track.id);
            effectWindow_->setTrack((tag.number > 0 ? juce::String{tag.number} + " " : juce::String{}) + tag.name, tag.fill,
                                    tag.ink);
            effectWindow_->onStatus = [this](const daw::Status& status) { reportStatus(status); };
            effectWindow_->onChanged = [this] { refresh(); };
            effectWindow_->onClose = [this] { closeEffect(); };
            addAndMakeVisible(*effectWindow_);
            effectWindow_->setCentrePosition(getLocalBounds().getCentre());
            effectWindow_->refresh();
            effectWindow_->grabKeyboardFocus();
            return;
        }
    }
}

void MainView::closeEffect()
{
    if (instrumentWindow_ != nullptr) {
        instrumentWindow_->setVisible(false);
        instrumentWindow_->onClose = nullptr;
        retired_.push_back(std::move(instrumentWindow_));
    }
    if (effectWindow_ != nullptr) {
        effectWindow_->setVisible(false);
        effectWindow_->onClose = nullptr;
        retired_.push_back(std::move(effectWindow_));  // pode estar chamando: morre no próximo tique
    }
}

void MainView::showAddEffect(Id track, juce::Component& source, juce::Rectangle<int> area)
{
    const auto at = getLocalArea(&source, area).getPosition();  // antes de fechar: source pode ser a lista
    closeOverlay();
    const auto tracks = backend_.tracks().list();
    const bool midi = tracks.ok() && std::any_of(tracks.value().begin(), tracks.value().end(), [track](const auto& info) {
        return info.id == track && info.kind == TrackKind::midi;
    });
    auto menu = std::make_unique<AddMenu>(midi && backend_.instruments().current(track).source == InstrumentSource::none);
    menu->onPickInstrument = [this, track](InstrumentKind kind) {
        closeOverlay();
        instrumentController_.choose(track, builtInInstrument(kind == InstrumentKind::sfz ? InstrumentSource::sfz
                                                                                          : InstrumentSource::drumRack));
    };
    menu->onPick = [this, track](EffectKind kind) {
        closeOverlay();
        reportStatus(addEffectWithDefaults(backend_, track, kind));
        refresh();
    };
    menu->onDismiss = [this] { closeOverlay(); };
    menu->showOver(*this, at);
    overlay_ = std::move(menu);
}

void MainView::showEffectList(Id track, juce::Component& source, juce::Rectangle<int> area)
{
    const auto anchor = getLocalArea(&source, area);
    closeOverlay();
    const auto tag = trackTagOf(backend_, track);
    const auto title = (tag.number > 0 ? juce::String{tag.number} + "  " : juce::String{}) + tag.name;
    auto list = std::make_unique<EffectsPopup>(backend_, track, title);
    auto* const view = list.get();
    list->onStatus = [this](const daw::Status& status) { reportStatus(status); };
    list->onChanged = [this] { refresh(); };
    list->onOpen = [this](Id effect) {
        closeOverlay();
        openEffect(effect);
    };
    list->onAdd = [this, view, track] { showAddEffect(track, *view, view->panelBounds().withHeight(0)); };
    list->onChain = [this, track] {
        closeOverlay();
        central_.timeline().selectRow(track, {});
        if (mixerFull_) {
            setMixerFull(false);
        }
        panel_.showPlugins(true);
        refresh();
    };
    list->onDismiss = [this] { closeOverlay(); };
    list->showOver(*this, anchor);
    overlay_ = std::move(list);
}

void MainView::showInstrumentMenu(Id track, juce::Point<int> at, const juce::String& query)
{
    closeOverlay();
    const auto tag = trackTagOf(backend_, track);
    auto menu = std::make_unique<InstrumentMenu>(tag.name, backend_.plugins().known(), backend_.instruments().current(track),
                                                 query);
    menu->onPick = [this, track](const InstrumentChoice& choice) {
        closeOverlay();
        instrumentController_.choose(track, choice);
    };
    menu->onOpenWindow = [this, id = backend_.instruments().current(track).id] {
        closeOverlay();
        reportStatus(backend_.plugins().showWindow(id));
    };
    menu->onDismiss = [this] { closeOverlay(); };
    menu->showOver(*this, at);
    overlay_ = std::move(menu);
}

void MainView::closeOverlay()
{
    if (overlay_ != nullptr) {
        overlay_->setVisible(false);
        retired_.push_back(std::move(overlay_));  // pode estar chamando: morre no próximo tique
    }
}

void MainView::reportStatus(const daw::Status& status)
{
    if (status.ok()) {
        return;
    }
    errorBanner_.setMessage(juce::String::fromUTF8(status.error().message.c_str()));
    errorBanner_.setVisible(true);
    errorBanner_.toFront(false);  // erro de um diálogo aparece por cima do véu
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
    // a janela pode ser menor que a largura pedida: o navegador encolhe sem perder a preferência
    const int cap = std::max(Navigator::kMinWidth, std::min(Navigator::kMaxWidth, w - kCentreMin));
    navigator_.setWidth(std::clamp(navWidth_, Navigator::kMinWidth, cap));
    navigator_.setLayout(navigatorOpen(), w < kCompactWidth);
    navigator_.setBounds(0, top, navigator_.preferredWidth(), h - top);
    // painel inferior: 38 px de abas e, aberto, 278 px de mixer; tela cheia do mixer troca a timeline por ele
    // Session: o painel começa só nas abas, sem aba acesa (mockup)
    panel_.setTabLit(!sessionShown() || sessionPanelOpen_);
    panel_.setOpen(sessionShown() ? sessionPanelOpen_ : panelOpen_);
    if (mixerFull_) {
        central_.timeline().closeOverlay();
        central_.setVisible(false);
        panel_.setTall(true);
        panel_.setBounds(navigator_.getRight(), top, w - navigator_.getRight(), h - top);
    } else {
        central_.setVisible(true);
        panel_.setTall(false);
        const int panelHeight = panel_.preferredHeight();
        central_.setBounds(navigator_.getRight(), top, w - navigator_.getRight(), h - top - panelHeight);
        panel_.setBounds(navigator_.getRight(), h - panelHeight, w - navigator_.getRight(), panelHeight);
    }
    bar_.setNavigatorOpen(navigatorOpen());
    bar_.update(view_, timelineView_);
    // acima do painel de baixo (mockup: 72 px na Timeline, 48 com o mixer em tela cheia)
    toast_.setBounds((w - Toast::kWidth) / 2,
                     h - (mixerFull_ ? 48 : panel_.getHeight() + 44) - Toast::kHeight, Toast::kWidth, Toast::kHeight);
    errorBanner_.setBounds((w - kErrorWidth) / 2, h - kErrorBottom - kErrorHeight, kErrorWidth, kErrorHeight);
    projectMenu_.setTopLeftPosition(kPopoverX, kPopoverY);
    themePicker_.setBounds(kPopoverX, kPopoverY, ThemePicker::kWidth, themePicker_.preferredHeight());
    scrim_.setBounds(getLocalBounds());
    if (modal_ != nullptr) {
        modal_->setBounds(juce::Rectangle<int>{modal_->getWidth(), modal_->getHeight()}.withCentre(getLocalBounds().getCentre()));
        // Diálogo mais alto que a tela (muitas entradas MIDI) encolhe em vez de ser cortado.
        const float fit = std::min(1.0f, static_cast<float>(h - 16) / static_cast<float>(std::max(1, modal_->getHeight())));
        const auto centre = getLocalBounds().getCentre().toFloat();
        modal_->setTransform(juce::AffineTransform::scale(fit, fit, centre.x, centre.y));
    }
}

bool MainView::sessionShown() const
{
    return !timelineView_ && !mixerFull_ && view_.projectOpen;
}

void MainView::openQuantiseMenu()
{
    const auto current = backend_.session().quantisation();
    if (!current.ok()) {
        return;
    }
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel_);
    for (const auto value : {Quantisation::none, Quantisation::beat, Quantisation::bar}) {
        menu.addItem(static_cast<int>(value) + 1, quantisationLabel(value), true, value == current.value());
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(bar_.quantiseButton()),
                       [safe = juce::Component::SafePointer<MainView>{this}](int picked) {
                           if (safe != nullptr && picked > 0) {
                               safe->reportStatus(safe->backend_.session().setQuantisation(static_cast<Quantisation>(picked - 1)));
                               safe->refresh();
                           }
                       });
}

bool MainView::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && toast_.isVisible() && overlay_ == nullptr && modal_ == nullptr) {
        toast_.dismiss();
        return true;
    }
    auto& timeline = central_.timeline();
    // menu de slot aberto: Esc e Del são dele
    if (modal_ == nullptr && sessionShown() && central_.session().handleKey(key)) {
        return true;
    }
    if (key == juce::KeyPress::escapeKey) {
        if (modal_ == nullptr && timeline.isVisible() && timeline.overlayOpen()) {
            return timeline.keyPressed(key);
        }
        closePopovers();
        closeModal();
        return true;
    }
    if (modal_ != nullptr) {
        return false;
    }
    // Tab alterna Session e Timeline (não enquanto se digita num campo de nome)
    if (key == juce::KeyPress::tabKey
        && dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) == nullptr) {
        handleAction(timelineView_ ? TransportBar::Action::session : TransportBar::Action::timeline);
        return true;
    }
    // M abre e fecha o mixer em tela cheia (não enquanto se digita num campo de nome)
    if (juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(key.getKeyCode())) == 'M'
        && !key.getModifiers().isAnyModifierKeyDown()
        && dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) == nullptr) {
        setMixerFull(!mixerFull_);
        return true;
    }
    // R grava; R de novo para (não enquanto se digita num campo de nome)
    if (juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(key.getKeyCode())) == 'R'
        && !key.getModifiers().isAnyModifierKeyDown()
        && dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) == nullptr) {
        handleAction(view_.state == TransportState::recording ? TransportBar::Action::stop : TransportBar::Action::record);
        return true;
    }
    // Del, F2, Ctrl+G: o foco fica na casca, a timeline só recebe por aqui (não com o mixer em tela cheia)
    if (!mixerFull_ && timeline.isVisible() && timeline.keyPressed(key)) {
        return true;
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
        case 'T': addTrack(modifiers.isShiftDown() ? daw::TrackKind::midi : daw::TrackKind::audio); return true;
        case 'B': setNavigatorOpen(!navigatorOpen()); return true;
        case 'O': requestOpen(); return true;
        case 'S': saveProject(); return true;
        case 'Z':
            if (modifiers.isShiftDown() ? view_.canRedo : view_.canUndo) {
                handleAction(modifiers.isShiftDown() ? TransportBar::Action::redo : TransportBar::Action::undo);
            }
            return true;
        case 'Y':
            if (view_.canRedo) {
                handleAction(TransportBar::Action::redo);
            }
            return true;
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
        case TransportBar::Action::loop:
            // Sem timeline ainda não há como marcar o trecho: loop vazio vira os 4 primeiros compassos.
            if (!view_.loop.enabled && view_.loop.to.value <= view_.loop.from.value) {
                reportStatus(transport.setLoop(Beats{0.0}, Beats{kDefaultLoopBeats}));
            }
            reportStatus(transport.setLoopEnabled(!view_.loop.enabled));
            break;
        case TransportBar::Action::tap: tapTempo(); break;
        case TransportBar::Action::exportWav: chooseExportPath(); break;
        case TransportBar::Action::devices: openDevices(); break;
        case TransportBar::Action::navigator: setNavigatorOpen(!navigatorOpen()); break;
        case TransportBar::Action::timeline: timelineView_ = true; setMixerFull(false); break;
        case TransportBar::Action::session: timelineView_ = false; setMixerFull(false); break;
        case TransportBar::Action::quantise: openQuantiseMenu(); break;
        case TransportBar::Action::bottomPanel: togglePanel(); break;
    }
    refresh();
}

// Na tela cheia, o botão do painel e a seta voltam para a tela com o painel aberto embaixo.
void MainView::togglePanel()
{
    if (mixerFull_) {
        setMixerFull(false);
        return;
    }
    bool& open = sessionShown() ? sessionPanelOpen_ : panelOpen_;
    open = !open;
    resized();
    refresh();
}

void MainView::setMixerFull(bool full)
{
    mixerFull_ = full;
    panelOpen_ = panelOpen_ || full;
    resized();
    refresh();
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
        case 3: saveProject(); break;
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
    runIfSaved([this] { newProject(); });
}

void MainView::newProject()
{
    reportStatus(backend_.project().createUntitled());
    refresh();
}

void MainView::addTrack(daw::TrackKind kind)
{
    if (!view_.projectOpen) {
        return;
    }
    if (sessionShown()) {
        central_.session().addTrack(kind);
        return;
    }
    timelineView_ = true;
    refresh();
    central_.timeline().addTrack(kind);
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
        refresh();
    });
}

void MainView::saveProject(std::function<void()> then)
{
    if (!view_.projectOpen) {
        return;
    }
    const auto finish = [this, then](const daw::Status& status) {
        reportStatus(status);
        refresh();
        if (status.ok() && then) {
            then();
        }
    };
    if (!backend_.project().isUntitled()) {
        finish(backend_.project().save());
        return;
    }
    const auto documents = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    chooser_ = std::make_unique<juce::FileChooser>("Salvar projeto", documents, "*.tracktionedit", true);
    chooser_->launchAsync(kSaveFlags, [this, finish](const juce::FileChooser& chosen) {
        const auto picked = chosen.getResult();
        if (picked == juce::File{}) {
            return;
        }
        const auto file = picked.hasFileExtension(".tracktionedit") ? picked : picked.withFileExtension(".tracktionedit");
        // O diálogo do Windows só confirmou a substituição do nome digitado, não do nome com extensão.
        finish(backend_.project().saveAs(toPath(file), file == picked));
    });
}

void MainView::runIfSaved(std::function<void()> action)
{
    // Parar antes: a gravação em curso vira clipe e o "Salvar" do diálogo funciona.
    if (const auto state = backend_.transport().state(); state.ok() && state.value() == TransportState::recording) {
        reportStatus(backend_.transport().stop());
        refresh();
    }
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
        saveProject(action);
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
    juce::Timer::callAfterDelay(kPaintBeforeExportMs, [safe = juce::Component::SafePointer<MainView>{this}, file] {
        if (safe == nullptr) {
            return;
        }
        const auto status = safe->backend_.exporter().exportWav(toPath(file));
        safe->closeModal();
        safe->reportStatus(status);
        safe->refresh();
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

void MainView::placeInstrument(const InstrumentChoice& choice)
{
    if (const auto selected = central_.timeline().selectedRow()) {
        instrumentController_.choose(*selected, choice);
    } else {
        createInstrumentTrack(choice);
    }
}

void MainView::createInstrumentTrack(const InstrumentChoice& choice)
{
    const auto tracks = backend_.tracks().list();
    const auto name = "MIDI " + std::to_string(tracks.ok() ? tracks.value().size() + 1 : 1);
    const auto added = backend_.tracks().add(TrackKind::midi, name);
    if (!added.ok()) {
        reportStatus(daw::Error{added.error().message});
        return;
    }
    central_.timeline().refresh();
    instrumentController_.choose(added.value(), choice);
}

DropSpot MainView::instrumentSpot(juce::Point<int> at)
{
    if (mixerFull_ || !central_.getBounds().contains(at)) {
        return {};
    }
    return central_.timeline().dropSpotAt(central_.timeline().getLocalPoint(this, at));
}

void MainView::dragInstrument(const InstrumentChoice& choice, juce::Point<int> screen, bool released)
{
    const auto at = getLocalPoint(nullptr, screen);
    const auto spot = instrumentSpot(at);
    if (!released) {
        dragTag_.show(juce::String::fromUTF8(choice.name.c_str()), juce::String::fromUTF8(dropHint(choice, spot).c_str()), at);
        return;
    }
    dragTag_.setVisible(false);
    if (!spot.inside) {
        return;
    }
    if (!spot.track) {
        createInstrumentTrack(choice);
    } else if (spot.midi) {
        instrumentController_.choose(*spot.track, choice);
    }  // faixa de áudio não aceita: a etiqueta já avisou
}

void MainView::applyInstrumentPreview(Preview preview)
{
    const auto tracks = backend_.tracks().list();
    if (!tracks.ok() || tracks.value().empty()) {
        return;
    }
    const auto track = tracks.value().front().id;
    panel_.showPlugins(true);
    resized();
    const auto menuAt = juce::Point<int>{panel_.getX() + 40, panel_.getY() + 60};
    const auto load = [this, track](bool failed, double age) {
        const auto current = backend_.instruments().current(track);
        const auto previous = current.source == InstrumentSource::none ? std::string{} : current.name;
        instrumentController_.setPreviewLoad(track, {{InstrumentSource::vst, "cena", "Cordas"}, previous,
                                                     InstrumentController::now() - age, failed});
        refresh();
        panel_.refreshChain();
        central_.timeline().refresh();
    };
    switch (preview) {
        case Preview::instrumentPick: showInstrumentMenu(track, menuAt); break;
        case Preview::instrumentList: navigator_.showInstruments(0); break;
        case Preview::instrumentDrag:
        case Preview::instrumentDragNew: {
            navigator_.showInstruments(0);
            central_.timeline().refresh();
            // sobre a primeira faixa, ou no espaço vazio abaixo dela
            const auto at = getLocalPoint(&central_.timeline(),
                                          juce::Point<int>{420, preview == Preview::instrumentDrag ? 90 : 400});
            dragInstrument(builtInInstrument(InstrumentSource::drumRack), localPointToGlobal(at), false);
            break;
        }
        case Preview::instrumentSearch: showInstrumentMenu(track, menuAt, "sam"); break;
        case Preview::instrumentNotFound: showInstrumentMenu(track, menuAt, "harpa"); break;
        case Preview::instrumentLoading: load(false, 0.0); break;
        case Preview::instrumentMixerLoading:
        case Preview::instrumentMixerFailed:
            panel_.showPlugins(false);
            load(preview == Preview::instrumentMixerFailed, 0.0);
            break;
        case Preview::instrumentSlow: load(false, 11.0); break;
        case Preview::instrumentFailed: load(true, 0.0); break;
        case Preview::noticePlaced:
            instrumentController_.onNotice(daw::noticePlaced("Sampler SFZ", "Teclado", "Drum rack"));
            break;
        case Preview::noticeRemoved: instrumentController_.onNotice(daw::noticeRemoved("Teclado")); break;
        case Preview::noticeFailed: instrumentController_.onNotice(daw::noticeFailed("Cordas", "Sampler SFZ", "Teclado")); break;
        case Preview::noticeAudio: instrumentController_.onNotice(daw::noticeAudioTrack("Guitarra")); break;
        default: break;
    }
}

void MainView::applyPreview(Preview preview)
{
    switch (preview) {
        case Preview::session:
        case Preview::sessionMidi:
        case Preview::sessionMenu:
        case Preview::sessionColour:
        case Preview::sessionMany:
        case Preview::sessionEmpty: timelineView_ = false; break;
        default: break;
    }
    refresh();
    switch (preview) {
        case Preview::session:
        case Preview::sessionMany:
        case Preview::sessionEmpty: break;
        case Preview::sessionMidi: central_.session().applyPreview(SessionView::Preview::midi, 1, 6); break;
        case Preview::sessionMenu: central_.session().applyPreview(SessionView::Preview::menu, 2, 2); break;
        case Preview::sessionColour: central_.session().applyPreview(SessionView::Preview::colour, 2, 2); break;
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
            refresh();
            break;
        case Preview::groupOpen: central_.timeline().applyScene(TimelineView::Scene::none); break;
        case Preview::groupCollapsed: central_.timeline().applyScene(TimelineView::Scene::groupCollapsed); break;
        case Preview::groupMenu: central_.timeline().applyScene(TimelineView::Scene::groupMenu); break;
        case Preview::colourTrack: central_.timeline().applyScene(TimelineView::Scene::colourTrack); break;
        case Preview::iconTrack: central_.timeline().applyScene(TimelineView::Scene::iconTrack); break;
        case Preview::autoLane: break;  // a faixa e os pontos são montados no snapshot
        case Preview::autoLaneTall: central_.timeline().applyScene(TimelineView::Scene::heights); break;
        case Preview::zoomOut:
        case Preview::zoomOutLong: central_.timeline().applyScene(TimelineView::Scene::zoomOut); break;
        case Preview::trackMenu: central_.timeline().applyScene(TimelineView::Scene::trackMenu); break;
        case Preview::colourClip: central_.timeline().applyScene(TimelineView::Scene::colourClip); break;
        case Preview::heights: central_.timeline().applyScene(TimelineView::Scene::heights); break;
        case Preview::selection: central_.timeline().applyScene(TimelineView::Scene::selection); break;
        case Preview::autoW: central_.timeline().applyScene(TimelineView::Scene::autoW); break;
        case Preview::autoH: central_.timeline().applyScene(TimelineView::Scene::autoH); break;
        case Preview::autoWH: central_.timeline().applyScene(TimelineView::Scene::autoWH); break;
        case Preview::timelineEmpty: break;  // o snapshot tira as faixas antes
        case Preview::panelClosed: panelOpen_ = false; break;
        case Preview::fxChain: panel_.showPlugins(true); break;
        case Preview::instrumentMenu:
            panel_.showPlugins(true);
            if (const auto tracks = backend_.tracks().list(); tracks.ok() && !tracks.value().empty()) {
                showAddEffect(tracks.value().front().id, panel_, panel_.getLocalBounds().withHeight(0).translated(40, 20));
            }
            break;
        case Preview::instrumentPick:
        case Preview::instrumentList:
        case Preview::instrumentDrag:
        case Preview::instrumentDragNew:
        case Preview::instrumentMixerLoading:
        case Preview::instrumentMixerFailed:
        case Preview::instrumentSearch:
        case Preview::instrumentNotFound:
        case Preview::instrumentLoading:
        case Preview::instrumentSlow:
        case Preview::instrumentFailed:
        case Preview::noticePlaced:
        case Preview::noticeRemoved:
        case Preview::noticeFailed:
        case Preview::noticeAudio: applyInstrumentPreview(preview); break;
        case Preview::fxWindow:
            panel_.showPlugins(true);
            if (const auto tracks = backend_.tracks().list(); tracks.ok() && !tracks.value().empty()) {
                if (const auto instrument = backend_.instruments().on(tracks.value().front().id)) {
                    openInstrument(*instrument);
                    break;
                }
                if (const auto effects = backend_.effects().list(tracks.value().front().id);
                    effects.ok() && !effects.value().empty()) {
                    openEffect(effects.value().front().id);
                }
            }
            break;
        case Preview::effectList:
            if (const auto tracks = backend_.tracks().list(); tracks.ok() && !tracks.value().empty()) {
                // ancorado onde fica o espaço de efeito do primeiro canal (no snapshot o mixer ainda não foi pintado)
                resized();
                showEffectList(tracks.value().front().id, panel_, {12, BottomPanel::kTabsHeight + 34, 42, 22});
            }
            break;
        case Preview::mixerFull: setMixerFull(true); break;
        case Preview::mixerFullEffects: setMixerFull(true); break;
        case Preview::mixerSolo: break;      // o solo é posto pelo snapshot (prepareScene)
        case Preview::mixerFullSolo:
        case Preview::mixerFullEmpty: setMixerFull(true); break;
        case Preview::mixerFullGroup:
            central_.timeline().applyScene(TimelineView::Scene::groupOpen);
            setMixerFull(true);
            break;
        case Preview::mixerFullGroupShut:
            central_.timeline().applyScene(TimelineView::Scene::groupCollapsed);
            setMixerFull(true);
            break;
    }
    resized();
}
}  // namespace daw::ui
