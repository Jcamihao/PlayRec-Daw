#include "core/ChannelTracks.h"
#include "core/PluginFolders.h"
#include "ui/shell/MainView.h"
#include "ui/options/Behaviour.h"
#include "ui/shell/ProjectsFolder.h"
#include "ui/options/OptionsController.h"
#include "ui/update/UpdateWindow.h"
#include "ui/update/Updates.h"

#include "ui/fx/amp/AmpWindow.h"

#include "ui/chain/ChainView.h"
#include "ui/session/SessionView.h"
#include "ui/timeline/TimelineView.h"

#include "core/Bpm.h"
#include "engine/Backend.h"
#include "ui/chain/ChainView.h"
#include "core/ports/ITracks.h"
#include "ui/dialogs/timbres/TimbreDialogs.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/widgets/Tint.h"

#include <algorithm>
#include <filesystem>

namespace daw::ui {
namespace {
// Camada do tamanho da janela com o menu dentro: clicar fora fecha.
class MenuCatcher : public juce::Component {
public:
    explicit MenuCatcher(std::unique_ptr<MenuPanel> menu) : menu_(std::move(menu)) { addAndMakeVisible(*menu_); }
    MenuPanel& menu() { return *menu_; }
    void mouseDown(const juce::MouseEvent&) override
    {
        if (onDismiss) {
            onDismiss();
        }
    }
    std::function<void()> onDismiss;

private:
    std::unique_ptr<MenuPanel> menu_;
};
}  // namespace
namespace {
constexpr int kCentreMin = 480;  // o navegador aberto nunca come mais que isto da largura da janela
constexpr int kTitleHeight = 24;
constexpr int kBarHeight = 32;
constexpr int kCompactWidth = 1600;  // abaixo disto somem os rótulos longos (tokens.css)
constexpr int kErrorWidth = 640;
constexpr int kErrorHeight = 54;
constexpr int kErrorBottom = 336;
constexpr double kTapResetMs = 2000.0;
constexpr size_t kTapHistory = 5;
constexpr int kTickHz = 10;
// .prc é o projeto do PlayRec; .tracktionedit, os salvos antes dele.
constexpr const char* kProjectWildcard = "*.prc;*.tracktionedit";
constexpr juce::uint32 kDoubleSpaceMs = 350;
constexpr double kDefaultLoopBeats = 16.0;  // 4 compassos, como no mockup vazio
constexpr int kPaintBeforeExportMs = 100;
const juce::String kNoInputText{juce::String::fromUTF8("Sem entrada de áudio. Conecte a interface ou escolha outra entrada.")};
const juce::String kErrorPreview{juce::String::fromUTF8("Não deu para importar guitarra_take3.wav. O arquivo está corrompido.")};

juce::File toFile(const std::filesystem::path& path)
{
    const auto utf8 = path.u8string();
    return juce::File{juce::String::fromUTF8(reinterpret_cast<const char*>(utf8.data()), static_cast<int>(utf8.size()))};
}

std::filesystem::path toPath(const juce::File& file)
{
    const auto utf8 = file.getFullPathName().toStdString();
    return std::filesystem::path{std::u8string{utf8.begin(), utf8.end()}};
}

bool isInside(juce::Component& area, const juce::Component* target)
{
    return target != nullptr && (target == &area || area.isParentOf(target));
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

    title_.onMenu = [this](int menu) { toggleMenu(menu); };
    title_.onMenuHover = [this](int menu) {
        if (openMenu_ >= 0 && openMenu_ != menu) {
            openMenu(menu);
        }
    };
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
    // rodapé: cada botão abre a sua parte; no que já está aberto, recolhe o painel
    footer_.onDevices = [this] { openOptions("audio"); };
    footer_.onFull = [this] { setMixerFull(!mixerFull_); };
    footer_.onMixer = [this] { showPanelPart(false); };
    footer_.onPlugins = [this] { showPanelPart(true); };
    footer_.onClip = [this] { showClipPanel(); };
    central_.timeline().onOpenEditor = [this](Id clip) { openClipEditor(clip); };
    central_.timeline().onSeparateStems = [this](Id clip) { openStems(clip); };
    central_.timeline().onDetailStem = [this](Id track) { openDetail(track); };
    footer_.onJob = [this] { reopenStems(); };
    central_.session().grid().onOpenEditor = [this](Id clip) { openClipEditor(clip); };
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
    // arrasto e roda no visor: 1 BPM por passo (Shift: 0,1), um passo de desfazer por gesto
    bar_.onTempoNudge = [this](int steps, bool fine, bool continuing) {
        const double step = fine ? 0.1 : 1.0;
        const double value = std::clamp(std::round((view_.tempo + steps * step) / step) * step, 20.0, 300.0);
        if (const auto bpm = Bpm::from(value)) {
            reportStatus(backend_.transport().setTempo(*bpm, continuing));
        }
        refresh();
    };

    statusBanner_.setMessage(kNoInputText);
    statusBanner_.setActionText("Escolher entrada");
    statusBanner_.onAction = [this] { openOptions("audio"); };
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
    timbres_ = std::make_unique<TimbresPanel>(backend_.timbres());
    timbres_->onStatus = [this](const daw::Status& status) { reportStatus(status); };
    timbres_->onClearSearch = [this] {
        navigator_.setSearchText({});
        timbres_->setSearch({});
    };
    navigator_.setCategoryPanel(Navigator::kTimbresCategory, *timbres_);
    navigator_.onSearch = [this](const juce::String& text) { timbres_->setSearch(text); };
    timbres_->onApply = [this](const std::string& id) { applyTimbre(id); };
    timbres_->onSave = [this] { saveTimbre(); };
    timbres_->onDelete = [this](const std::string& id) { askDeleteTimbre(id); };
    timbres_->onDrag = [this](const std::string& id, const juce::String& name, juce::Point<int> screen) {
        dragTimbre(id, name, getLocalPoint(nullptr, screen));
    };
    timbres_->onDrop = [this](const std::string& id, juce::Point<int> screen) {
        const auto track = dropTrackAt(getLocalPoint(nullptr, screen));
        endTimbreDrag();
        if (track) {
            applyTimbre(id, *track);
        }
    };
    timbres_->onDragCancel = [this] { endTimbreDrag(); };
    addChildComponent(timbreGhost_);
    backend_.project().addListener(*this);
    panel_.chain().onTimbreMenu = [this](Id track, juce::Component& source, juce::Rectangle<int> area) {
        showTimbreMenu(track, source, area);
    };
    panel_.chain().onSaveTimbre = [this](Id track) { saveTimbreOf(track); };
    central_.timeline().onTimbreAction = [this](Id track, TimelineView::TimbreAction action) {
        auto& timbres = backend_.timbres();
        switch (action) {
            case TimelineView::TimbreAction::update: reportStatus(timbres.update(track)); break;
            case TimelineView::TimbreAction::revert: reportStatus(timbres.revert(track)); break;
            case TimelineView::TimbreAction::detach: reportStatus(timbres.detach(track)); break;
            case TimelineView::TimbreAction::saveNew: saveTimbreOf(track); return;
            case TimelineView::TimbreAction::choose:
                central_.timeline().selectRow(track, juce::ModifierKeys{});
                setNavigatorOpen(true);
                navigator_.showCategory(Navigator::kTimbresCategory);
                refresh();
                timbres_->refresh();
                return;
        }
        refresh();
        timbres_->refresh();
    };
    menu_.onPick = [this](std::function<void()> action) {
        closePopovers();
        action();
    };

    addAndMakeVisible(title_);
    addAndMakeVisible(bar_);
    addAndMakeVisible(statusBanner_);
    addAndMakeVisible(navigator_);
    addAndMakeVisible(central_);
    addAndMakeVisible(panel_);
    addAndMakeVisible(footer_);
    addAndMakeVisible(errorBanner_);
    addChildComponent(toast_);
    addChildComponent(dragTag_);
    navigator_.connect(backend_);
    navigator_.targetName = [this] {
        const auto selected = central_.timeline().selectedTrack();
        return selected ? trackNameOf(*selected) : juce::String{};
    };
    navigator_.onInsert = [this](const nav::Row& row) {
        const auto selected = central_.timeline().selectedTrack();
        if (!selected) {
            reportStatus(daw::Error{"Escolha uma faixa na timeline."});
            return;
        }
        insertRow(*selected, row);
    };
    navigator_.onOpenProject = [this](const juce::File& file) {
        runIfSaved([this, file] {
            reportStatus(backend_.project().open(toPath(file)));
            refresh();
        });
    };
    navigator_.onScanPlugins = [this] {
        openOptions("plugins");
        options().startScan();
        scanWasRunning_ = true;
    };
    navigator_.onPlaceInstrument = [this](const InstrumentChoice& choice) { placeInstrument(choice); };
    navigator_.onCreateTrack = [this](const InstrumentChoice& choice) { createInstrumentTrack(choice); };
    navigator_.onDragInstrument = [this](const InstrumentChoice& choice, juce::Point<int> screen, bool released) {
        dragInstrument(choice, screen, released);
    };
    navigator_.onDragEffect = [this](const nav::Row& row, juce::Point<int> screen, bool released) {
        dragEffect(row, screen, released);
    };
    addChildComponent(menu_);
    addAndMakeVisible(scrim_);
    scrim_.setVisible(false);
    statusBanner_.setVisible(false);
    errorBanner_.setVisible(false);
    refresh();
}

MainView::~MainView()
{
    backend_.devices().setMidiListener({});
    stopTimer();
    meterTimer_.stopTimer();
    backend_.project().removeListener(*this);
    setLookAndFeel(nullptr);
    ThemeStore::instance().removeChangeListener(this);
}

void MainView::start()
{
    startTimerHz(kTickHz);
    meterTimer_.startTimerHz(30);
    newProject();  // o app sempre abre com um projeto vazio
    grabKeyboardFocus();
}

void MainView::paint(juce::Graphics& g)
{
    g.fillAll(token("fundo"));
}

void MainView::changeListenerCallback(juce::ChangeBroadcaster*)
{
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

void MainView::updateMeters()
{
    const auto levels = backend_.levels().levels();
    central_.timeline().updateLevels(levels);
    panel_.updateLevels(levels, backend_.levels().masterId());
}

void MainView::timerCallback()
{
    retired_.clear();
    refresh();
    optionsTick();
    stemsTick();
}

namespace {
// Timbre de cada faixa para a linha do cabeçalho da timeline (lido no refresh, nunca no desenho).
std::map<Id, TimelineView::TimbreMark> timelineTimbreMarks(Backend& backend)
{
    std::map<Id, TimelineView::TimbreMark> marks;
    const auto tracks = backend.tracks().list();
    if (!tracks.ok()) {
        return marks;
    }
    for (const auto& track : tracks.value()) {
        TimelineView::TimbreMark mark;
        const auto state = backend.timbres().onTrack(track.id);
        if (state.ok()) {
            mark.empty = state.value().chain.empty();
            if (!state.value().id.empty()) {
                mark.attached = true;
                mark.name = juce::String::fromUTF8(state.value().name.c_str());
                mark.modified = state.value().modified;
                mark.missing = daw::anyMissing(state.value().chain);
            }
        }
        marks[track.id] = mark;
    }
    return marks;
}
}  // namespace

void MainView::refresh()
{
    view_ = readTransportView(backend_);
    if (demoTransport_) {
        demoTransport_(view_);
    }
    if (timbres_) {
        syncTimbreTrack();
        navigator_.syncTarget();
        // ler timbre abre arquivos: só quando o motor avisa que o projeto (ou a biblioteca) mudou
        if (std::exchange(timbresDirty_, false)) {
            central_.timeline().setTimbreMarks(timelineTimbreMarks(backend_));
            timbres_->refresh();
            navigator_.reload();
        }
    }
    title_.setProject(view_.projectName, view_.unsaved && view_.projectOpen);
    bar_.setNavigatorOpen(navigatorOpen());
    bar_.setPanelOpen(sessionShown() ? sessionPanelOpen_ : panelOpen_);
    bar_.setMixerFull(mixerFull_);
    bar_.setFollow(central_.timeline().follow());
    bar_.update(view_, timelineView_);
    panel_.refresh(view_.hasInput);
    footer_.refresh({panel_.isOpen(), panel_.showsPlugins(), mixerFull_, sessionShown(), panel_.showsClip()});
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
            if (info.id == effect && info.kind == EffectKind::vst) {
                reportStatus(showPluginWindow(backend_, effect));  // a tela é a do próprio plugin
                return;
            }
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
        reportStatus(showPluginWindow(backend_, id));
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
    if (shortcuts_ != nullptr) {
        shortcuts_->setBounds(getLocalBounds());
    }
    const int w = getWidth();
    const int h = getHeight();
    title_.setBounds(0, 0, w, kTitleHeight);
    bar_.setBounds(0, kTitleHeight, w, kBarHeight);

    int top = kTitleHeight + kBarHeight;
    if (statusBanner_.isVisible()) {
        statusBanner_.setBounds(0, top, w, statusBanner_.preferredHeight());
        top += statusBanner_.preferredHeight();
    }
    // a janela pode ser menor que a largura pedida: o navegador encolhe sem perder a preferência
    const int cap = std::max(Navigator::kMinWidth, std::min(Navigator::kMaxWidth, w - kCentreMin));
    navigator_.setWidth(std::clamp(navWidth_, Navigator::kMinWidth, cap));
    navigator_.setLayout(navigatorOpen());
    navigator_.setBounds(0, top, navigator_.preferredWidth(), h - top - FooterBar::kHeight);
    footer_.setBounds(0, h - FooterBar::kHeight, w, FooterBar::kHeight);
    // painel inferior e, sempre, o rodapé de 28 px; tela cheia do mixer troca a timeline por ele
    panel_.setOpen(sessionShown() ? sessionPanelOpen_ : panelOpen_);
    footer_.refresh({panel_.isOpen(), panel_.showsPlugins(), mixerFull_, sessionShown(), panel_.showsClip()});
    if (mixerFull_) {
        central_.timeline().closeOverlay();
        central_.setVisible(false);
        panel_.setTall(true);
        panel_.setBounds(navigator_.getRight(), top, w - navigator_.getRight(), h - top - FooterBar::kHeight);
    } else {
        central_.setVisible(true);
        panel_.setTall(false);
        const int panelHeight = panel_.preferredHeight(h);
        const int bottom = h - FooterBar::kHeight;
        central_.setBounds(navigator_.getRight(), top, w - navigator_.getRight(), bottom - top - panelHeight);
        panel_.setBounds(navigator_.getRight(), bottom - panelHeight, w - navigator_.getRight(), panelHeight);
    }
    bar_.setNavigatorOpen(navigatorOpen());
    bar_.update(view_, timelineView_);
    // acima do painel de baixo (mockup: 72 px na Timeline, 48 com o mixer em tela cheia)
    toast_.setBounds((w - Toast::kWidth) / 2,
                     h - (mixerFull_ ? 48 : panel_.getHeight() + 72) - Toast::kHeight, Toast::kWidth, Toast::kHeight);
    errorBanner_.setBounds((w - kErrorWidth) / 2, h - kErrorBottom - kErrorHeight, kErrorWidth, kErrorHeight);
    scrim_.setBounds(getLocalBounds());
    if (updateWindow_ != nullptr && updateWindow_->isVisible()) {
        updateWindow_->setBounds(getLocalBounds().withSizeKeepingCentre(std::min(UpdateWindow::kWidth, w - 32),
                                                                        std::min(UpdateWindow::kHeight, h - 56)));
    }
    if (options_ != nullptr && options_->view().isVisible()) {
        auto& view = options_->view();
        // No centro; em tela menor que a janela, a altura encolhe e só o conteúdo rola.
        view.setBounds(getLocalBounds().withSizeKeepingCentre(std::min(OptionsView::kWidth, w - 16),
                                                              std::min(OptionsView::kHeight, h - 16)));
    }
    if (modal_ != nullptr) {
        if (auto* window = exportWindow()) {
            window->fit(h - 40);  // design: 20 px de folga em cima e embaixo; o meio rola
        }
        if (auto* window = stemsWindow()) {
            window->fit(h - 56);  // design: no máximo 544 em 600 de altura
        }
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
    for (const auto value : {Quantisation::none, Quantisation::beat, Quantisation::bar, Quantisation::twoBars,
                             Quantisation::fourBars}) {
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
    // campo de texto focado: a tecla é dele (espaço e letras não disparam atalhos)
    if (dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) != nullptr) {
        return false;
    }
    // atalhos de teclado abertos: Esc fecha; o resto não chega ao app
    if (shortcuts_ != nullptr) {
        if (key == juce::KeyPress::escapeKey) {
            closeShortcuts();
        }
        return true;
    }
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
        if (modal_ == nullptr && timeline.isVisible() && (timeline.overlayOpen() || timeline.noticeOpen())) {
            return timeline.keyPressed(key);
        }
        if (openMenu_ < 0 && modal_ == nullptr && updateWindow_ != nullptr && updateWindow_->isVisible()) {
            closeUpdate();
            return true;
        }
        if (openMenu_ < 0 && modal_ == nullptr && options_ != nullptr && options_->view().isVisible()) {
            return options_->view().keyPressed(key);
        }
        closePopovers();
        if (auto* window = exportWindow()) {
            window->escape();  // Esc na exportação: fecha a lista, cancela ou fecha a janela
            return true;
        }
        closeModal();
        return true;
    }
    if (modal_ != nullptr) {
        return false;
    }
    if (key == juce::KeyPress{',', juce::ModifierKeys::commandModifier, 0}) {
        openOptions();
        return true;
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
    if (!mixerFull_ && panel_.clipEditor().handleKey(key)) {
        return true;
    }
    // Del, F2, Ctrl+G: o foco fica na casca, a timeline só recebe por aqui (não com o mixer em tela cheia)
    if (!mixerFull_ && timeline.isVisible() && timeline.keyPressed(key)) {
        return true;
    }
    const auto modifiers = key.getModifiers();
    if (key == juce::KeyPress::spaceKey) {
        // dois toques seguidos: para e volta a agulha ao início, como o duplo clique em Parar
        const auto now = juce::Time::getMillisecondCounter();
        const bool twice = lastSpaceMs_ != 0 && now - lastSpaceMs_ < kDoubleSpaceMs;
        lastSpaceMs_ = twice ? 0 : now;
        if (twice) {
            handleAction(TransportBar::Action::stop);
            handleAction(TransportBar::Action::rewind);
        } else {
            handleAction(view_.state == TransportState::stopped ? TransportBar::Action::play : TransportBar::Action::stop);
        }
        return true;
    }
    if (!modifiers.isCtrlDown()) {
        // tecla que nenhum atalho usou: vai para o mapa (mapas.txt), se houver
        const auto name = key.getTextDescription().removeCharacters(" ").toLowerCase().toStdString();
        if (mapRouter_ != nullptr) {
            reportStatus(mapRouter_->key(name));
        }
        return false;
    }
    const auto letter = juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(key.getKeyCode()));
    switch (letter) {
        case 'N': requestNew(); return true;
        case 'T': addTrack(modifiers.isShiftDown() ? daw::TrackKind::midi : daw::TrackKind::audio); return true;
        case 'B': setNavigatorOpen(!navigatorOpen()); return true;
        case 'F': setNavigatorOpen(true); navigator_.focusSearch(); return true;
        case 'O': requestOpen(); return true;
        case 'S': saveProject({}, modifiers.isShiftDown()); return true;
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
    // Del e Ctrl+A são das notas só enquanto o último clique foi no editor de clipe
    panel_.clipEditor().setActive(isInside(panel_.clipEditor(), e.eventComponent));
    // clique fora do visor de BPM confirma o que foi digitado
    if (bar_.tempoEditing() && !bar_.isTempoField(e.eventComponent)) {
        bar_.commitTempo();
    }
    if (openMenu_ < 0) {
        return;
    }
    const auto* target = e.eventComponent;
    if (isInside(menu_, target) || isInside(title_, target)) {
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
        case TransportBar::Action::rewind:  // duplo clique em Parar
            reportStatus(transport.seek(Seconds{0.0}));
            central_.timeline().showStart();
            break;
        case TransportBar::Action::follow: central_.timeline().setFollow(!central_.timeline().follow()); break;
        case TransportBar::Action::record: reportStatus(transport.record()); break;
        case TransportBar::Action::undo: reportStatus(backend_.history().undo()); break;
        case TransportBar::Action::redo: reportStatus(backend_.history().redo()); break;
        case TransportBar::Action::metronome: reportStatus(transport.setMetronome(!view_.metronome)); break;
        case TransportBar::Action::countIn: openCountInMenu(); break;
        case TransportBar::Action::loop:
            // Sem timeline ainda não há como marcar o trecho: loop vazio vira os 4 primeiros compassos.
            if (!view_.loop.enabled && view_.loop.to.value <= view_.loop.from.value) {
                reportStatus(transport.setLoop(Beats{0.0}, Beats{kDefaultLoopBeats}));
            }
            reportStatus(transport.setLoopEnabled(!view_.loop.enabled));
            break;
        case TransportBar::Action::tap: tapTempo(); break;
        case TransportBar::Action::exportWav: openExport(); break;
        case TransportBar::Action::devices: openOptions("audio"); break;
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

void MainView::showPanelPart(bool plugins)
{
    bool& open = sessionShown() ? sessionPanelOpen_ : panelOpen_;
    const bool shown = open && !mixerFull_ && !panel_.showsClip() && panel_.showsPlugins() == plugins;
    if (mixerFull_) {
        setMixerFull(false);
    }
    panel_.showPlugins(plugins);
    open = !shown;
    resized();
    refresh();
}

// Botão "Clipe" do rodapé: abre o editor; já aberto, recolhe o painel.
void MainView::showClipPanel()
{
    bool& open = sessionShown() ? sessionPanelOpen_ : panelOpen_;
    const bool shown = open && !mixerFull_ && panel_.showsClip();
    if (mixerFull_) {
        setMixerFull(false);
    }
    panel_.showClip();
    open = !shown;
    resized();
    refresh();
}

void MainView::openClipEditor(Id clip)
{
    bool& open = sessionShown() ? sessionPanelOpen_ : panelOpen_;
    if (mixerFull_) {
        setMixerFull(false);
    }
    panel_.showClip();
    open = true;
    resized();
    panel_.clipEditor().open(clip);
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

void MainView::addChannelTracks()
{
    const auto created = daw::createChannelTracks(backend_.devices(), backend_.tracks(), preferences(), newTrackColour());
    reportStatus(created.ok() ? daw::Status{std::monostate{}} : daw::Status{created.error()});
    refresh();
}

void MainView::requestOpen()
{
    runIfSaved([this] { chooseOpenPath(); });
}

void MainView::chooseOpenPath()
{
    const auto start = projectsFolder().isDirectory() ? projectsFolder() : legacyProjectsFolder();
    chooser_ = std::make_unique<juce::FileChooser>("Abrir projeto", start, kProjectWildcard, true);
    chooser_->launchAsync(kOpenFlags, [this](const juce::FileChooser& chosen) {
        const auto file = chosen.getResult();
        if (file == juce::File{}) {
            return;
        }
        openProjectFile(file);
    });
}

void MainView::openProjectFile(const juce::File& file)
{
    reportStatus(backend_.project().open(toPath(file)));
    refresh();
}

void MainView::saveProject(std::function<void()> then, bool saveAs)
{
    if (!view_.projectOpen) {
        return;
    }
    const bool untitled = backend_.project().isUntitled();
    if (!untitled && !saveAs) {
        startSave({}, false, std::move(then));
        return;
    }
    // A pasta de projetos (a do instalador); num projeto já salvo, ao lado da pasta dele.
    auto start = projectsFolder();
    if (!start.createDirectory()) {  // unidade removida, sem permissão
        start = defaultProjectsFolder();
        start.createDirectory();
    }
    if (const auto path = backend_.project().path(); !untitled && path.ok()) {
        const auto file = toFile(path.value());
        start = file.getParentDirectory();
        if (start.getFileName().equalsIgnoreCase(file.getFileNameWithoutExtension())) {
            start = start.getParentDirectory();
        }
    }
    chooser_ = std::make_unique<juce::FileChooser>(saveAs ? "Salvar como" : "Salvar projeto", start, "*.prc", true);
    chooser_->launchAsync(kSaveFlags, [this, then](const juce::FileChooser& chosen) {
        const auto picked = chosen.getResult();
        if (picked == juce::File{}) {
            return;
        }
        const auto file = picked.hasFileExtension(".prc") ? picked : picked.withFileExtension(".prc");
        // O diálogo do Windows só confirmou a substituição do nome digitado, não do nome com extensão.
        startSave(file, file == picked, then);
    });
}

// path vazio: salvar no arquivo atual. A cópia dos arquivos trava a tela: o aviso é desenhado antes.
void MainView::startSave(const juce::File& path, bool overwrite, std::function<void()> then)
{
    showModal(std::make_unique<ExportDialog>(juce::String::fromUTF8("Copiando os arquivos para a pasta do projeto"),
                                             "Salvando o projeto"));
    juce::Timer::callAfterDelay(kPaintBeforeExportMs, [safe = juce::Component::SafePointer<MainView>{this}, path,
                                                       overwrite, then] {
        if (safe == nullptr) {
            return;
        }
        juce::MouseCursor::showWaitCursor();
        auto& project = safe->backend_.project();
        const auto status = path == juce::File{} ? project.save() : project.saveAs(toPath(path), overwrite);
        const auto missing = project.takeSaveWarnings();
        juce::MouseCursor::hideWaitCursor();
        safe->closeModal();
        safe->reportStatus(status);
        safe->refresh();
        if (!missing.empty()) {
            // Fica na tela: quem ia fechar ou trocar de projeto repete o comando depois de ler.
            std::string text = "projeto salvo, mas ficaram fora da pasta: ";
            for (std::size_t i = 0; i < missing.size(); ++i) {
                text += (i == 0 ? "" : "; ") + missing[i];
            }
            safe->reportStatus(daw::Status{daw::Error{text}});
        } else if (status.ok() && then) {
            then();
        }
    });
}

void MainView::runIfSaved(std::function<void()> action)
{
    abortExport();  // antes de fechar ou trocar de projeto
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

void MainView::openExport()
{
    if (!view_.projectOpen || view_.state == TransportState::recording) {
        return;
    }
    closePopovers();
    // O som para: exportar exige o transporte parado.
    if (view_.state == TransportState::playing) {
        reportStatus(backend_.transport().stop());
        refresh();
    }
    backend_.preview().stop();
    auto window = std::make_unique<ExportWindow>(
        ExportWindow::read(backend_, view_.projectName, central_.timeline().markedTracks()), &backend_.exporter());
    window->onClose = [this] {
        // o botão que chamou morre junto com a janela
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<MainView>{this}] {
            if (safe != nullptr && safe->exportWindow() != nullptr) {
                safe->closeModal();
                safe->refresh();
            }
        });
    };
    showModal(std::move(window));
}

namespace {
// Cor e número da faixa, como a timeline mostra.
Tint tintOfTrack(const std::vector<TrackInfo>& tracks, Id track)
{
    int number = 0;
    for (const auto& info : tracks) {
        if (info.kind != TrackKind::group) {
            ++number;
        }
        if (info.id == track) {
            return info.colour ? tintOfHex(info.colour->hex())
                               : tintOfToken("faixa", (std::max(1, number) - 1) % 8 + 1);
        }
    }
    return tintOfToken("faixa", 1);
}

// A janela de um trabalho em andamento ou com falha: a do Detalhar quando o modelo é de uma parte.
StemsWindow::Kind kindOf(StemModel model)
{
    switch (model) {
    case StemModel::drumSplit: return StemsWindow::Kind::drums;
    case StemModel::vocalsSplit: return StemsWindow::Kind::voice;
    case StemModel::guitarSplit: return StemsWindow::Kind::guitar;
    case StemModel::roformerHybrid:
    case StemModel::htdemucs4:
    case StemModel::htdemucs6:
    case StemModel::fission: break;
    }
    return StemsWindow::Kind::stems;
}
}  // namespace

void MainView::openStems(Id clip)
{
    if (!view_.projectOpen) {
        return;
    }
    // Uma de cada vez: pedir outra abre a que está rodando.
    const auto status = backend_.stems().status();
    if (status.state == StemState::running) {
        clip = status.clip;
    } else {
        backend_.stems().dismiss();
    }
    StemsWindow::Target target;
    target.clip = clip;
    if (const auto source = backend_.stems().inspect(clip); source.ok()) {
        target.source = source.value();
    } else if (status.state == StemState::running) {
        target.source.name = status.options.name;
    } else {
        reportStatus(daw::Error{source.error().message});
        return;
    }
    if (status.state == StemState::running) {
        target.kind = kindOf(status.options.model);
        if (target.kind != StemsWindow::Kind::stems) {
            target.source.name = status.options.name;
        }
    }
    const auto clips = backend_.clips().list();
    const auto tracks = backend_.tracks().list();
    if (clips.ok() && tracks.ok()) {
        for (const auto& info : clips.value()) {
            if (info.id == clip) {
                const auto tint = tintOfTrack(tracks.value(), info.track);
                target.wave = tint.bg;
                target.colourHex = draw::hexOf(tint.bg);
            }
        }
    }
    showStems(std::make_unique<StemsWindow>(&backend_, std::move(target)));
}

void MainView::openDetail(Id track)
{
    // Como no Separar: uma de cada vez, e o resultado já visto é descartado ao abrir de novo.
    const auto status = backend_.stems().status();
    if (status.state == StemState::running) {
        openStems(status.clip);
        return;
    }
    backend_.stems().dismiss();
    const auto tracks = backend_.tracks().list();
    const auto clips = backend_.clips().list();
    if (!tracks.ok() || !clips.ok()) {
        return;
    }
    StemsWindow::Target target;
    std::optional<Id> group;
    for (const auto& info : tracks.value()) {
        if (info.id == track) {
            target.kind = info.stem == "vocals" ? StemsWindow::Kind::voice
                          : info.stem == "guitar" ? StemsWindow::Kind::guitar
                                                  : StemsWindow::Kind::drums;
            target.source.name = info.name;
            group = info.group;
        }
    }
    for (const auto& info : tracks.value()) {
        if (group && info.id == *group) {
            target.group = juce::String::fromUTF8(info.name.c_str());
        }
    }
    target.wave = tintOfTrack(tracks.value(), track).bg;
    for (const auto& info : clips.value()) {
        if (info.track == track && !info.scene) {
            target.clip = info.id;
            if (const auto source = backend_.stems().inspect(info.id); source.ok()) {
                target.source.seconds = source.value().seconds;
            }
            break;
        }
    }
    showStems(std::make_unique<StemsWindow>(&backend_, std::move(target)));
}

void MainView::reopenStems()
{
    openStems(backend_.stems().status().clip);
}

void MainView::showStems(std::unique_ptr<StemsWindow> window)
{
    // o botão que chamou morre junto com a janela: fecha depois do clique
    window->onClose = [this] {
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<MainView>{this}] {
            if (safe != nullptr && safe->stemsWindow() != nullptr) {
                safe->closeModal();
                safe->refresh();
                safe->central_.timeline().refresh();
            }
        });
    };
    window->onFolders = [this] {
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<MainView>{this}] {
            if (safe != nullptr) {
                safe->openOptions("arquivos");
            }
        });
    };
    showModal(std::move(window));
}

void MainView::stemsTick()
{
    const auto status = backend_.stems().status();
    const int percent = static_cast<int>(status.progress * 100.0);
    if (status.state == StemState::running) {
        footer_.setJob(status.paused ? juce::String{"Em pausa"}
                                     : "Separando " + juce::String::fromUTF8(status.options.name.c_str()),
                       percent);
    } else {
        footer_.setJob({}, 0);
    }
    const bool ended = stemsSeen_ == StemState::running && status.state != StemState::running;
    stemsSeen_ = status.state;
    if (!ended) {
        return;
    }
    central_.timeline().refresh();
    if (stemsWindow() != nullptr) {
        return;  // a janela mostra o resultado
    }
    if (status.state == StemState::done) {
        const auto count = static_cast<int>(status.created.size());
        const auto group = juce::String::fromUTF8(stemGroupName(status.options.name).c_str());
        toast_.onAction = [this] {
            reportStatus(backend_.history().undo());
            refresh();
            central_.timeline().refresh();
        };
        toast_.show(juce::String{count} + (count == 1 ? " faixa criada" : " faixas criadas"),
                    (kindOf(status.options.model) == StemsWindow::Kind::stems
                         ? "No grupo " + group
                         : "Logo abaixo de " + juce::String::fromUTF8(status.options.name.c_str()))
                        + juce::String::fromUTF8(". O original ficou mudo."),
                    "Desfazer", "Ctrl+Z", false);
        backend_.stems().dismiss();
    } else if (status.state == StemState::failed) {
        toast_.onAction = [this] { reopenStemsFailure(); };
        toast_.show(juce::String::fromUTF8("A separação parou"), juce::String::fromUTF8("Abra a janela para ver o motivo."),
                    "Ver", {}, true);
    }
    resized();
}

// Reabre a janela com a falha guardada (openStems descartaria o resultado).
void MainView::reopenStemsFailure()
{
    const auto status = backend_.stems().status();
    StemsWindow::Target target;
    target.clip = status.clip;
    if (const auto source = backend_.stems().inspect(status.clip); source.ok()) {
        target.source = source.value();
    }
    target.kind = kindOf(status.options.model);
    if (target.kind != StemsWindow::Kind::stems) {
        target.source.name = status.options.name;
    }
    target.wave = token("faixa-1");
    showStems(std::make_unique<StemsWindow>(&backend_, std::move(target)));
}

// Snapshot: o áudio de exemplo dos mockups St* e Dt*, sem motor por trás.
void MainView::showStemsExample(StemsWindow::Kind kind, std::optional<StemsWindow::Preview> preview)
{
    StemsWindow::Target target;
    target.kind = kind;
    target.source.name = kind == StemsWindow::Kind::drums   ? "Bateria"
                         : kind == StemsWindow::Kind::voice ? "Voz"
                         : kind == StemsWindow::Kind::guitar ? "Guitarra"
                                                             : "ensaio";
    target.source.file = "ensaio.wav";
    target.source.seconds = 75.0;
    target.source.sampleRate = 48000;
    target.source.channels = 2;
    target.group = "Stems de ensaio";
    target.wave = token("faixa-1");
    auto window = std::make_unique<StemsWindow>(nullptr, std::move(target));
    auto* shown = window.get();
    showModal(std::move(window));
    if (preview) {
        shown->applyPreview(*preview);
    }
    resized();
}

// Snapshot: o projeto de exemplo dos mockups Exp*, sem motor por trás.
void MainView::showExportExample(ExportWindow::Preview preview)
{
    ExportWindow::Data data;
    data.projectName = juce::String::fromUTF8(preview == ExportWindow::Preview::exists ? "Estrada à noite v1" : "Estrada à noite");
    int number = 0;
    for (const auto* track : {"Bateria", "Baixo", "Teclado", "Guitarra", "Pad", "Voz", "Coro"}) {
        ++number;
        data.tracks.push_back({static_cast<Id>(number), number, track});
    }
    data.marked = {1, 2};
    data.endBeats = 120.0;
    data.loopFrom = 16.0;
    data.loopTo = 48.0;
    data.tempo = 96.0;
    data.sampleRate = 48000;
    data.folder = juce::File{juce::String::fromUTF8("D:\\Música\\PlayRec\\Projetos\\Estrada à noite\\Exportações")};
    auto window = std::make_unique<ExportWindow>(std::move(data), nullptr);
    auto* shown = window.get();
    showModal(std::move(window));
    shown->applyPreview(preview);
    resized();
}

void MainView::abortExport()
{
    if (auto* window = exportWindow()) {
        window->abort();
    }
}

void MainView::showModal(std::unique_ptr<juce::Component> component)
{
    closePopovers();
    abortExport();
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
    abortExport();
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
    const auto added = addTrackWithDefaults(backend_, TrackKind::midi, name);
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
    // sobre a aba Plugins, o instrumento vai para a faixa da cadeia
    auto spot = instrumentSpot(at);
    auto chain = chainTrackAt(at);
    if (!chain && !pointerOn(central_.timeline(), at)) {
        chain = dropTrackAt(at);  // coluna da Session ou canal do mixer
    }
    if (chain) {
        bool midi = false;
        if (const auto tracks = backend_.tracks().list(); tracks.ok()) {
            for (const auto& info : tracks.value()) {
                midi = midi || (info.id == *chain && info.kind == TrackKind::midi);
            }
        }
        spot = {};
        spot.inside = true;
        spot.track = *chain;
        spot.midi = midi;
        spot.name = std::string{trackNameOf(*chain).toRawUTF8()};
        spot.current = midi ? backend_.instruments().current(*chain) : TrackInstrument{};
    }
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
        showChainFor(*spot.track);
    } else {
        instrumentController_.choose(*spot.track, choice);  // faixa de áudio: recusa com aviso e oferece a saída
    }
}

std::optional<Id> MainView::chainTrackAt(juce::Point<int> at)
{
    if (!panel_.isOpen() || !panel_.showsPlugins() || !panel_.getBounds().contains(at)) {
        return std::nullopt;
    }
    return panel_.chain().track();
}

void MainView::insertRow(Id track, const nav::Row& row)
{
    if (row.effect) {
        reportStatus(addEffectWithDefaults(backend_, track, *row.effect));
    } else if (const auto loaded = backend_.plugins().load(track, row.identifier); !loaded.ok()) {
        reportStatus(daw::Error{loaded.error().message});
    } else {
        showChainFor(track);
        reportStatus(showPluginWindow(backend_, loaded.value(), true));
        return;
    }
    showChainFor(track);
}

void MainView::showChainFor(Id track)
{
    central_.timeline().refresh();
    central_.timeline().selectRow(track, {});
    if (mixerFull_) {
        setMixerFull(false);
    }
    (sessionShown() ? sessionPanelOpen_ : panelOpen_) = true;
    panel_.showPlugins(true);
    resized();
    refresh();
    panel_.refreshChain();
}

void MainView::dragEffect(const nav::Row& row, juce::Point<int> screen, bool released)
{
    const auto at = getLocalPoint(nullptr, screen);
    // aba Plugins, faixa da timeline, coluna da Session ou canal do mixer
    auto track = chainTrackAt(at);
    if (!track) {
        track = dropTrackAt(at);
    }
    const auto spot = instrumentSpot(at);
    const bool empty = !track && spot.inside && !spot.track;  // espaço vazio da timeline
    if (!released) {
        showDropTrack(track, at);
        dragTag_.show(row.name, track ? juce::String{"Inserir em "} + trackNameOf(*track)
                                : empty ? juce::String{"Criar uma faixa"} : juce::String{"Solte numa faixa"}, at);
        return;
    }
    showDropTrack(std::nullopt, at);
    dragTag_.setVisible(false);
    if (empty) {
        const auto tracks = backend_.tracks().list();
        const auto name = "Track " + std::to_string(tracks.ok() ? tracks.value().size() + 1 : 1);
        const auto added = addTrackWithDefaults(backend_, TrackKind::audio, name);
        if (!added.ok()) {
            reportStatus(daw::Error{added.error().message});
            return;
        }
        track = added.value();
    }
    if (track) {
        insertRow(*track, row);
    }
}

void MainView::applyNavigatorPreview(Preview preview)
{
    switch (preview) {
        case Preview::navSamples: navigator_.showCategory(nav::samples); navigator_.selectNamed("bumbo_seco"); break;
        case Preview::navLargura:
            navigator_.showCategory(nav::samples);
            navigator_.selectNamed("bumbo_seco");
            navigator_.showResizeHandle();
            break;
        case Preview::navEstreito: navigator_.showCategory(nav::samples); navigator_.selectNamed("bumbo_seco"); break;
        case Preview::navTodos: navigator_.showCategory(nav::all); navigator_.selectNamed("bumbo_seco"); break;
        case Preview::navPlugins: navigator_.showCategory(nav::plugins); break;
        case Preview::navInstrumentos: navigator_.showCategory(nav::instruments); navigator_.selectNamed("Drum rack"); break;
        case Preview::navEfeitos:
            if (const auto tracks = backend_.tracks().list(); tracks.ok() && !tracks.value().empty()) {
                central_.timeline().selectRow(tracks.value().back().id, juce::ModifierKeys{});  // o "Inserir em …" do design
            }
            navigator_.showCategory(nav::effects);
            navigator_.syncTarget();
            navigator_.selectNamed("Compressor");
            break;
        case Preview::navClipes: navigator_.showCategory(nav::clips); break;
        case Preview::navProjetos: navigator_.showCategory(nav::projects); break;
        case Preview::navLugar: navigator_.showPlace(0); break;
        case Preview::navSemResultado:
            navigator_.showCategory(nav::samples);
            navigator_.setSearchText("sanfona");
            break;
        case Preview::navVazio: navigator_.showPlace(2); break;  // Downloads vazio no snapshot
        case Preview::navMenu: navigator_.showCategory(nav::samples); navigator_.openMenuNamed("coro_aberto"); break;
        default: break;
    }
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

void MainView::openShortcuts()
{
    closePopovers();
    if (shortcuts_ != nullptr) {
        return;
    }
    shortcuts_ = std::make_unique<ShortcutsView>();
    shortcuts_->onClose = [this] { closeShortcuts(); };
    addAndMakeVisible(*shortcuts_);
    shortcuts_->setBounds(getLocalBounds());
    shortcuts_->toFront(false);
    shortcuts_->grabKeyboardFocus();
    repaint();
}

void MainView::closeShortcuts()
{
    if (shortcuts_ != nullptr) {
        removeChildComponent(shortcuts_.get());
        retired_.push_back(std::move(shortcuts_));
    }
    grabKeyboardFocus();
    repaint();
}

void MainView::applyPreview(Preview preview)
{
    switch (preview) {
        case Preview::clipAudio:
        case Preview::clipMidi: {
            const bool midi = preview == Preview::clipMidi;
            const auto clips = backend_.clips().list();
            auto first = clips.ok() ? clips.value() : std::vector<ClipInfo>{};
            if (!midi) {
                std::reverse(first.begin(), first.end());
            }
            for (const auto& clip : first) {
                const auto detail = backend_.clips().detail(clip.id);
                if (clip.scene || !detail.ok() || detail.value().midi != midi) {
                    continue;
                }
                if (midi && backend_.notes().list(clip.id).value().empty()) {
                    const int pitches[] = {60, 63, 67, 68, 67, 63, 65, 70};
                    for (int i = 0; i < 8; ++i) {
                        auto note = roll::noteAt(i * 0.5, pitches[i], 0.5, false, clip.length.value, 70 + i * 6);
                        backend_.notes().add(clip.id, note);
                    }
                }
                central_.timeline().selectClip(clip.id);
                openClipEditor(clip.id);
                panel_.clipEditor().selectNote(3);
                break;
            }
            break;
        }
        case Preview::clipEmpty: showClipPanel(); break;
        case Preview::shortcuts:
            openShortcuts();
            break;
        case Preview::session:
        case Preview::sessionMidi:
        case Preview::sessionMenu:
        case Preview::sessionColour:
        case Preview::sessionMany:
        case Preview::sessionEmpty:
        case Preview::timbreSoltaSession:
        case Preview::timbreSoltaNao: timelineView_ = false; break;
        default: break;
    }
    refresh();
    if (preview >= Preview::navSamples && preview <= Preview::navMenu) {
        applyNavigatorPreview(preview);
    }
    switch (preview) {
        case Preview::session:
        case Preview::sessionMany:
        case Preview::sessionEmpty: break;
        case Preview::sessionMidi: central_.session().applyPreview(SessionView::Preview::midi, 1, 6); break;
        case Preview::sessionMenu: central_.session().applyPreview(SessionView::Preview::menu, 2, 2); break;
        case Preview::sessionColour: central_.session().applyPreview(SessionView::Preview::colour, 2, 2); break;
        case Preview::none: break;
        case Preview::menu: {
            openMenu(0);
            auto rows = menuRows(0);
            rows[2].highlighted = true;  // "Salvar" aceso, como no mockup
            menu_.setRows(std::move(rows));
            break;
        }
        case Preview::unsaved: showUnsaved([] {}); break;
        case Preview::exporting:
            showModal(std::make_unique<ExportDialog>(juce::String::fromUTF8("Estrada à noite.wav"), "Salvando o projeto"));
            break;
        case Preview::exportMenu: {
            openMenu(0);
            auto rows = menuRows(0);
            for (auto& row : rows) {
                row.highlighted = row.label == juce::String::fromUTF8("Exportar áudio");
            }
            menu_.setRows(std::move(rows));
            break;
        }
        case Preview::stemsJanela: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::twelveOff); break;
        case Preview::stemsQuatro: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::four); break;
        case Preview::stemsSemModelo: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::noModel); break;
        case Preview::stemsSemFission: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::noFission); break;
        case Preview::stemsGravando: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::recording); break;
        case Preview::stemsSeparando: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::running); break;
        case Preview::stemsPausa: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::paused); break;
        case Preview::stemsPronto: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::done); break;
        case Preview::stemsMemoria: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::memory); break;
        case Preview::stemsDisco: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::disk); break;
        case Preview::stemsAudio: showStemsExample(StemsWindow::Kind::stems, StemsWindow::Preview::audio); break;
        case Preview::stemsBateria: showStemsExample(StemsWindow::Kind::drums, std::nullopt); break;
        case Preview::stemsVoz: showStemsExample(StemsWindow::Kind::voice, std::nullopt); break;
        case Preview::stemsGuitarra: showStemsExample(StemsWindow::Kind::guitar, std::nullopt); break;
        case Preview::stemsRodape: footer_.setJob("Separando ensaio", 42); break;
        case Preview::exportSetup: showExportExample(ExportWindow::Preview::setup); break;
        case Preview::exportOrigin: showExportExample(ExportWindow::Preview::originList); break;
        case Preview::exportMp3: showExportExample(ExportWindow::Preview::mp3); break;
        case Preview::exportCd: showExportExample(ExportWindow::Preview::cd); break;
        case Preview::exportChoose: showExportExample(ExportWindow::Preview::choose); break;
        case Preview::exportExists: showExportExample(ExportWindow::Preview::exists); break;
        case Preview::exportTracks: showExportExample(ExportWindow::Preview::tracks); break;
        case Preview::exportRunning: showExportExample(ExportWindow::Preview::running); break;
        case Preview::exportDone: showExportExample(ExportWindow::Preview::done); break;
        case Preview::exportFailed: showExportExample(ExportWindow::Preview::failed); break;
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
        case Preview::editClip: central_.timeline().applyScene(TimelineView::Scene::editClip); break;
        case Preview::editClips: central_.timeline().applyScene(TimelineView::Scene::editClips); break;
        case Preview::editEmpty: central_.timeline().applyScene(TimelineView::Scene::editEmpty); break;
        case Preview::editNotice: central_.timeline().applyScene(TimelineView::Scene::editNotice); break;
        case Preview::editPasted: central_.timeline().applyScene(TimelineView::Scene::editPasted); break;
        case Preview::editRecording: panelOpen_ = false; central_.timeline().applyScene(TimelineView::Scene::editRecording); break;
        case Preview::editCutNotice: central_.timeline().applyScene(TimelineView::Scene::editCutNotice); break;
        case Preview::editCut: central_.timeline().applyScene(TimelineView::Scene::editCut); break;
        case Preview::editJoined: central_.timeline().applyScene(TimelineView::Scene::editJoined); break;
        case Preview::editClipsMin: panelOpen_ = false; central_.timeline().applyScene(TimelineView::Scene::editClipsMin); break;
        case Preview::editClipsTheme: central_.timeline().applyScene(TimelineView::Scene::editClipsTheme); break;
        case Preview::editTracksMin: panelOpen_ = false; central_.timeline().applyScene(TimelineView::Scene::editTracks); break;
        case Preview::editMarkMin: panelOpen_ = false; central_.timeline().applyScene(TimelineView::Scene::editMark); break;
        case Preview::colourClip: central_.timeline().applyScene(TimelineView::Scene::colourClip); break;
        case Preview::heights: central_.timeline().applyScene(TimelineView::Scene::heights); break;
        case Preview::selection: central_.timeline().applyScene(TimelineView::Scene::selection); break;
        case Preview::autoW: central_.timeline().applyScene(TimelineView::Scene::autoW); break;
        case Preview::autoH: central_.timeline().applyScene(TimelineView::Scene::autoH); break;
        case Preview::autoWH: central_.timeline().applyScene(TimelineView::Scene::autoWH); break;
        case Preview::timelineEmpty: break;  // o snapshot tira as faixas antes
        case Preview::panelClosed: panelOpen_ = false; break;
        case Preview::fxChain: panel_.showPlugins(true); resized(); break;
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
                showEffectList(tracks.value().front().id, panel_, {12, 62, 42, 20});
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
        case Preview::timbreNavegador:
        case Preview::timbreNavBusca:
        case Preview::timbreNavFavoritos:
        case Preview::timbreNavNada:
        case Preview::timbreNavVazio:
        case Preview::timbreNavAusente:
        case Preview::timbreMenu:
        case Preview::timbreRenomeia:
        case Preview::timbreSalva:
        case Preview::timbreSalvaIgual:
        case Preview::timbreTroca:
        case Preview::timbreTrocaAusente:
        case Preview::timbreApaga:
        case Preview::timbreMinimaSalva:
        case Preview::timbreFaixa:
        case Preview::timbreFaixaAlterada:
        case Preview::timbreFaixaAusente:
        case Preview::timbreFaixaMenu:
        case Preview::timbreMinimaTroca:
        case Preview::timbreArrasta:
        case Preview::timbreSoltaMixer:
        case Preview::timbreSoltaCheio:
        case Preview::timbreSoltaSession:
        case Preview::timbreSoltaNao:
        case Preview::timbreMixer:
        case Preview::timbreAplicado:
        case Preview::timbreTema:
        case Preview::timbreAlturas:
        case Preview::timbreMinima:
        case Preview::timbreTiraMenu: applyTimbrePreview(preview); break;
    }
    resized();
}

namespace {
std::vector<std::string> labelsOf(const std::vector<TimbrePlugin>& plugins)
{
    std::vector<std::string> out;
    for (const auto& plugin : plugins) {
        out.push_back(timbres::pluginName(plugin));
    }
    return out;
}

std::vector<std::string> missingLabelsOf(const std::vector<TimbrePlugin>& plugins)
{
    std::vector<std::string> out;
    for (const auto& plugin : plugins) {
        if (plugin.missing || !plugin.missingFile.empty()) {
            out.push_back(timbres::pluginName(plugin));
        }
    }
    return out;
}
}  // namespace

// Faixa do "Aplicar em …": a selecionada na timeline (o painel só relê quando ela muda).
void MainView::syncTimbreTrack()
{
    const auto selected = central_.timeline().selectedTrack();
    juce::String name;
    if (selected) {
        if (const auto tracks = backend_.tracks().list(); tracks.ok()) {
            for (const auto& track : tracks.value()) {
                if (track.id == *selected) {
                    name = juce::String::fromUTF8(track.name.c_str());
                }
            }
        }
    }
    timbres_->setTrack(selected, name);
}

void MainView::projectChanged()
{
    timbresDirty_ = true;
}

// O ponto está na parte visível do componente? (isVisible em vez de isShowing: o snapshot não tem janela)
bool MainView::pointerOn(const juce::Component& component, juce::Point<int> at) const
{
    for (const auto* c = &component; c != nullptr && c != this; c = c->getParentComponent()) {
        if (!c->isVisible()) {
            return false;
        }
    }
    return component.getLocalBounds().contains(component.getLocalPoint(this, at));
}

std::optional<Id> MainView::dropTrackAt(juce::Point<int> at)
{
    if (modal_ != nullptr) {
        return std::nullopt;
    }
    auto& timeline = central_.timeline();
    if (pointerOn(timeline, at)) {
        return timeline.trackAt(timeline.getLocalPoint(this, at));
    }
    if (pointerOn(central_.session(), at)) {
        return central_.session().trackAt(central_.session().getLocalPoint(this, at));
    }
    if (pointerOn(panel_, at)) {
        return panel_.trackAt(panel_.getLocalPoint(this, at));
    }
    return std::nullopt;
}

// Contorno em quem recebe e a dica junto do mouse.
void MainView::showDropTrack(std::optional<Id> track, juce::Point<int> at)
{
    auto& timeline = central_.timeline();
    const bool onTimeline = pointerOn(timeline, at);
    const bool onSession = pointerOn(central_.session(), at);
    const bool onPanel = pointerOn(panel_, at);
    timeline.setDropTrack(onTimeline ? track : std::nullopt);
    central_.session().grid().setDropTrack(onSession ? track : std::nullopt);
    panel_.setDropTrack(onPanel ? track : std::nullopt);
}

void MainView::dragTimbre(const std::string& id, const juce::String& name, juce::Point<int> at)
{
    const auto track = dropTrackAt(at);
    bool accepts = false;
    if (dragHint_.isEmpty() || track != dragTarget_) {
        dragTarget_ = track;
        std::string hint = timbres::dropHint({}, false, false, false);
        std::optional<Id> outline;
        if (track) {
            bool midi = false;
            if (const auto tracks = backend_.tracks().list(); tracks.ok()) {
                for (const auto& info : tracks.value()) {
                    midi = midi || (info.id == *track && info.kind == TrackKind::midi);
                }
            }
            bool instrument = false;
            for (const auto& timbre : backend_.timbres().list()) {
                instrument = instrument || (timbre.id == id && timbre.instrument);
            }
            const auto plan = backend_.timbres().preview(id, *track);
            const bool blocked = !plan.ok() || !plan.value().blocked.empty();
            hint = timbres::dropHint(trackNameOf(*track).toStdString(), midi, instrument,
                                     plan.ok() && !plan.value().leaving.empty());
            if (blocked && !(instrument && !midi)) {
                hint = plan.ok() ? plan.value().blocked : plan.error().message;
            }
            accepts = !blocked;
        }
        outline = accepts ? track : std::nullopt;
        dragHint_ = juce::String::fromUTF8(hint.c_str());
        showDropTrack(outline, at);
    }
    timbreGhost_.show(name, dragHint_, at);
}

void MainView::endTimbreDrag()
{
    timbreGhost_.setVisible(false);
    showDropTrack(std::nullopt, {});
    dragTarget_.reset();
    dragHint_ = {};
}

// Menu "Timbre" aberto pela tira da cadeia (os mesmos itens do menu da faixa).
void MainView::showTimbreMenu(Id track, juce::Component& source, juce::Rectangle<int> area)
{
    const auto at = getLocalArea(&source, area);
    closeOverlay();
    auto catcher = std::make_unique<MenuCatcher>(std::make_unique<MenuPanel>(central_.timeline().timbreMenuItems(track)));
    catcher->onDismiss = [this] { closeOverlay(); };
    auto* menu = &catcher->menu();
    menu->onDone = [safe = juce::Component::SafePointer<MainView>{this}] {
        juce::MessageManager::callAsync([safe] {
            if (safe != nullptr) {
                safe->closeOverlay();
            }
        });
    };
    addAndMakeVisible(*catcher);
    catcher->setBounds(getLocalBounds());
    menu->setTopLeftPosition(std::clamp(at.getRight() + 4, 0, std::max(0, getWidth() - menu->getWidth())),
                             std::clamp(at.getY(), 0, std::max(0, getHeight() - menu->getHeight())));
    overlay_ = std::move(catcher);
}

// Aplicar: o motor diz se bloqueia (faixa errada), se pergunta (cadeia com alterações ou vazia) ou se aplica direto.
void MainView::applyTimbre(const std::string& id)
{
    if (const auto selected = central_.timeline().selectedTrack()) {
        applyTimbre(id, *selected);
    } else {
        reportStatus(daw::Error{"Escolha uma faixa para aplicar o timbre."});
    }
}

void MainView::applyTimbre(const std::string& id, Id track)
{
    auto& timbres = backend_.timbres();
    const auto plan = timbres.preview(id, track);
    if (!plan.ok()) {
        reportStatus(daw::Status{plan.error()});
        return;
    }
    if (!plan.value().blocked.empty()) {
        reportStatus(daw::Error{plan.value().blocked});
        return;
    }
    if (!plan.value().confirm) {
        commitTimbre(id, track);
        return;
    }
    const auto current = timbres.onTrack(track);
    const auto listed = timbres.list();
    std::string currentName;
    bool modified = false;
    std::vector<TimbrePlugin> leaving;
    if (current.ok()) {
        modified = current.value().modified;
        leaving = current.value().chain;
        for (const auto& timbre : listed) {
            if (timbre.id == current.value().id) {
                currentName = timbre.name;
            }
        }
    }
    std::string enteringName;
    for (const auto& timbre : listed) {
        if (timbre.id == id) {
            enteringName = timbre.name;
        }
    }
    auto dialog = std::make_unique<ReplaceChainDialog>(trackNameOf(track), currentName, modified, labelsOf(leaving),
                                                       juce::String::fromUTF8(enteringName.c_str()), labelsOf(plan.value().entering),
                                                       missingLabelsOf(plan.value().entering));
    dialog->onReplace = [this, id, track] {
        closeModal();
        commitTimbre(id, track);
    };
    dialog->onSaveFirst = [this, id, track] {
        closeModal();
        saveTimbre(std::make_pair(id, track));
    };
    dialog->onCancel = [this] { closeModal(); };
    showModal(std::move(dialog));
}

void MainView::commitTimbre(const std::string& id, Id track)
{
    reportStatus(backend_.timbres().apply(id, track));
    refresh();
    timbres_->refresh();
}

// Salvar a cadeia da faixa. "then" é o timbre que entra depois de salvar (caminho "Salvar a atual antes").
void MainView::saveTimbre(const std::optional<std::pair<std::string, Id>>& then)
{
    const auto selected = central_.timeline().selectedTrack();
    if (!selected) {
        reportStatus(daw::Error{"Escolha uma faixa para salvar como timbre."});
        return;
    }
    saveTimbreOf(*selected, then);
}

void MainView::saveTimbreOf(Id track, const std::optional<std::pair<std::string, Id>>& then)
{
    auto& timbres = backend_.timbres();
    const auto state = timbres.onTrack(track);
    if (!state.ok()) {
        reportStatus(daw::Status{state.error()});
        return;
    }
    auto dialog = std::make_unique<SaveTimbreDialog>(trackNameOf(track), timbres.list(), labelsOf(state.value().chain),
                                                     juce::String{});
    dialog->onSave = [this, track, then](const SaveTimbreDialog::Choice& choice) {
        closeModal();
        const auto saved = backend_.timbres().save(track, choice.name, choice.group, choice.favorite, choice.replace);
        if (!saved.ok()) {
            reportStatus(daw::Status{saved.error()});
            timbres_->refresh();
            return;
        }
        if (then) {
            commitTimbre(then->first, then->second);
        } else {
            refresh();
            timbres_->refresh();
        }
    };
    dialog->onCancel = [this] { closeModal(); };
    showModal(std::move(dialog));
}

void MainView::askDeleteTimbre(const std::string& id)
{
    std::string name;
    for (const auto& timbre : backend_.timbres().list()) {
        if (timbre.id == id) {
            name = timbre.name;
        }
    }
    auto dialog = std::make_unique<DeleteTimbreDialog>(name);
    dialog->onDelete = [this, id] {
        closeModal();
        reportStatus(backend_.timbres().remove(id));
        timbres_->refresh();
    };
    dialog->onCancel = [this] { closeModal(); };
    showModal(std::move(dialog));
}

juce::String MainView::trackNameOf(Id track) const
{
    if (const auto tracks = backend_.tracks().list(); tracks.ok()) {
        for (const auto& item : tracks.value()) {
            if (item.id == track) {
                return juce::String::fromUTF8(item.name.c_str());
            }
        }
    }
    return {};
}

// Cenas do navegador de timbres e dos diálogos, com os timbres e a cadeia que o snapshot prepara.
void MainView::applyTimbrePreview(Preview preview)
{
    noInputDismissed_ = true;  // o mockup não mostra o aviso de entrada (o snapshot não tem dispositivo)
    timbresDirty_ = true;      // sem laço de mensagens, o aviso de mudança do desfazer não chega
    if (preview == Preview::timbreMinima) {
        panelOpen_ = false;
    }
    if (preview == Preview::timbreArrasta || preview == Preview::timbreSoltaCheio || preview == Preview::timbreMixer
        || preview == Preview::timbreAplicado || preview == Preview::timbreTema || preview == Preview::timbreAlturas
        || preview == Preview::timbreTiraMenu) {
        if (preview == Preview::timbreSoltaCheio || preview == Preview::timbreMixer) {
            setMixerFull(true);
        } else {
            panel_.showPlugins(true);
        }
    }
    if (preview == Preview::timbreMinimaSalva || preview == Preview::timbreMinimaTroca) {
        panelOpen_ = false;  // Minima: painel inferior fechado, navegador recolhido (o snapshot recolhe)
        preview = preview == Preview::timbreMinimaSalva ? Preview::timbreSalvaIgual : Preview::timbreTroca;
    }
    refresh();
    auto& timbres = backend_.timbres();
    const auto listed = timbres.list();
    const auto idNamed = [&listed](const std::string& name) -> std::string {
        for (const auto& timbre : listed) {
            if (timbre.name == name) {
                return timbre.id;
            }
        }
        return {};
    };
    const auto guitarra = [this]() -> std::optional<Id> {
        if (const auto tracks = backend_.tracks().list(); tracks.ok()) {
            for (const auto& track : tracks.value()) {
                if (track.name == "Guitarra") {
                    return track.id;
                }
            }
        }
        return std::nullopt;
    }();
    const auto nameOfId = [&listed](const std::string& id) -> std::string {
        for (const auto& timbre : listed) {
            if (timbre.id == id) {
                return timbre.name;
            }
        }
        return {};
    };
    const auto showNav = [this, guitarra](const juce::String& selected, const juce::String& search, bool favourites) {
        if (guitarra) {
            central_.timeline().selectRow(*guitarra, juce::ModifierKeys{});  // a faixa do "Aplicar em …" do design
        }
        navigator_.showCategory(Navigator::kTimbresCategory);
        navigator_.setSearchText(search);
        timbres_->setSearch(search);
        timbres_->setFavoritesOnly(favourites);
        timbres_->refresh();
        timbres_->selectNamed(selected);
        syncTimbreTrack();
    };
    // arrasto: o ponteiro vai ao meio da faixa que recebe (procurada na tela, como o mouse faria)
    const auto dragOver = [this, preview, &idNamed](const char* trackName, const char* timbre) {
        const int top = preview == Preview::timbreSoltaMixer ? panel_.getY() : 60;  // no mixer: só o painel de baixo
        juce::Rectangle<int> area;
        const auto tracks = backend_.tracks().list();
        if (!tracks.ok()) {
            return;
        }
        for (const auto& track : tracks.value()) {
            if (track.name != trackName) {
                continue;
            }
            for (int y = top; y < getHeight(); y += 8) {
                for (int x = navigator_.getRight(); x < getWidth(); x += 8) {
                    if (dropTrackAt({x, y}) == track.id) {
                        area = area.isEmpty() ? juce::Rectangle<int>{x, y, 1, 1} : area.getUnion({x, y, 1, 1});
                    }
                }
            }
        }
        dragTimbre(idNamed(timbre), juce::String::fromUTF8(timbre), area.getCentre());
    };
    switch (preview) {
        case Preview::timbreNavegador: showNav("Base de estrada", {}, false); break;
        case Preview::timbreNavBusca: showNav("Piano de palco", "pia", false); break;
        case Preview::timbreArrasta:
        case Preview::timbreSoltaMixer:
        case Preview::timbreSoltaCheio:
        case Preview::timbreSoltaSession:
            showNav("Base de estrada", {}, false);
            refresh();
            resized();
            dragOver("Guitarra", "Solo sujo");
            break;
        case Preview::timbreSoltaNao:
            showNav("Base de estrada", {}, false);
            refresh();
            resized();
            dragOver("Bateria", "Piano de palco");
            break;
        case Preview::timbreMixer:
        case Preview::timbreTema:
            showNav("Surf de mola", {}, false);
            refresh();
            break;
        case Preview::timbreAplicado:
            showNav("Base de estrada", {}, false);
            refresh();
            break;
        case Preview::timbreTiraMenu:
            showNav("Base de estrada", {}, false);
            refresh();
            resized();
            panel_.chain().openTimbreMenu();
            break;
        case Preview::timbreAlturas:
            showNav("Base de estrada", {}, false);
            refresh();
            central_.timeline().applyScene(TimelineView::Scene::timbreAlturas);
            break;
        case Preview::timbreMinima:
            showNav("Base de estrada", {}, false);
            refresh();
            break;
        case Preview::timbreNavFavoritos: showNav("Base de estrada", {}, true); break;
        case Preview::timbreNavNada: showNav({}, "sanfona", false); break;
        case Preview::timbreNavVazio: showNav({}, {}, false); break;
        case Preview::timbreNavAusente: showNav("Surf de mola", {}, false); break;
        case Preview::timbreFaixa:
        case Preview::timbreFaixaAlterada:
        case Preview::timbreFaixaAusente:
            if (guitarra) {
                central_.timeline().selectRow(*guitarra, juce::ModifierKeys{});
            }
            refresh();
            break;
        case Preview::timbreFaixaMenu:
            if (guitarra) {
                central_.timeline().selectRow(*guitarra, juce::ModifierKeys{});
            }
            refresh();
            central_.timeline().applyScene(TimelineView::Scene::timbreMenu);
            break;
        case Preview::timbreMenu:
            showNav("Base de estrada", {}, false);
            timbres_->openMenuNamed("Base de estrada");
            break;
        case Preview::timbreRenomeia:
            showNav("Base de estrada", {}, false);
            timbres_->renameNamed("Base de estrada");
            break;
        case Preview::timbreSalva:
        case Preview::timbreSalvaIgual: {
            if (!guitarra) {
                break;
            }
            const auto track = timbres.onTrack(*guitarra);
            const auto chain = track.ok() ? track.value().chain : std::vector<TimbrePlugin>{};
            const juce::String initial = preview == Preview::timbreSalva ? "Base com mola" : "Base de estrada";
            auto dialog = std::make_unique<SaveTimbreDialog>(juce::String{"Guitarra"}, listed, labelsOf(chain), initial);
            dialog->onCancel = [this] { closeModal(); };
            showModal(std::move(dialog));
            break;
        }
        case Preview::timbreTroca:
        case Preview::timbreTrocaAusente: {
            if (!guitarra) {
                break;
            }
            const auto track = timbres.onTrack(*guitarra);
            if (!track.ok()) {
                break;
            }
            const std::string enteringName = preview == Preview::timbreTroca ? "Solo sujo" : "Surf de mola";
            const auto plan = timbres.preview(idNamed(enteringName), *guitarra);
            const auto entering = plan.ok() ? plan.value().entering : std::vector<TimbrePlugin>{};
            const std::string current = nameOfId(track.value().id);
            auto dialog = std::make_unique<ReplaceChainDialog>(juce::String{"Guitarra"}, current, track.value().modified,
                                                               labelsOf(track.value().chain), juce::String{enteringName},
                                                               labelsOf(entering), missingLabelsOf(entering));
            dialog->onCancel = [this] { closeModal(); };
            showModal(std::move(dialog));
            break;
        }
        case Preview::timbreApaga: {
            auto dialog = std::make_unique<DeleteTimbreDialog>("Base de estrada");
            dialog->onCancel = [this] { closeModal(); };
            showModal(std::move(dialog));
            break;
        }
        default: break;
    }
}
}  // namespace daw::ui
