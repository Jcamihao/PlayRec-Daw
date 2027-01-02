// Barra de menus da MainView: os itens de cada menu (mockup Main, lista MI) e o que cada um faz.
// Item sem ação aparece desabilitado: ainda não há motor para ele.
#include "ui/shell/MainView.h"
#include "ui/update/Updates.h"

#include "engine/Backend.h"
#include "ui/theme/ThemeStore.h"

namespace daw::ui {
namespace {
juce::String utf8(const char* text)
{
    return juce::String::fromUTF8(text);
}

constexpr int kMenuY = 25;
constexpr int kOptionsMenu = 6;
}  // namespace

std::vector<AppMenuRow> MainView::menuRows(int menu)
{
    const bool open = view_.projectOpen;
    const std::function<void()> noEngine = [] {};  // sem motor ainda: aparência normal do design, sem ação
    const auto when = [](bool enabled, std::function<void()> action) {
        return enabled ? std::move(action) : std::function<void()>{};
    };
    // Os itens de edição e de zoom repetem o atalho: o menu passa pelo mesmo caminho da tecla.
    const auto press = [this](int code, int mods = 0, juce::juce_wchar text = 0) {
        return std::function<void()>{[this, code, mods, text] { keyPressed({code, juce::ModifierKeys{mods}, text}); }};
    };
    const int ctrl = juce::ModifierKeys::ctrlModifier;
    const int ctrlShift = ctrl | juce::ModifierKeys::shiftModifier;
    const auto act = [this](TransportBar::Action action) {
        return std::function<void()>{[this, action] { handleAction(action); }};
    };
    const bool recording = view_.state == TransportState::recording;

    switch (menu) {
        case 0:
            return {{"Novo projeto", "Ctrl+N", [this] { requestNew(); }},
                    {"Abrir projeto", "Ctrl+O", [this] { requestOpen(); }},
                    {"Salvar", "Ctrl+S", when(open, [this] { saveProject(); })},
                    {"Salvar como", "Ctrl+Shift+S", when(open, [this] { saveProject({}, true); })},
                    {utf8("Exportar áudio"), {}, when(open && !recording, act(TransportBar::Action::exportWav)), false, true}};
        case 1:
            return {{"Desfazer", "Ctrl+Z", when(view_.canUndo, act(TransportBar::Action::undo))},
                    {"Refazer", "Ctrl+Y", when(view_.canRedo, act(TransportBar::Action::redo))},
                    {"Copiar", "Ctrl+C", press('C', ctrl), false, true},
                    {"Recortar", "Ctrl+X", press('X', ctrl)},
                    {"Colar", "Ctrl+V", press('V', ctrl)},
                    {"Duplicar", "Ctrl+D", press('D', ctrl)},
                    {"Cortar na marca", "Ctrl+E", press('E', ctrl), false, true},
                    {"Consolidar", "Ctrl+J", press('J', ctrl)},
                    {"Apagar", "Del", press(juce::KeyPress::deleteKey), false, true},
                    {"Selecionar tudo", "Ctrl+A", press('A', ctrl)}};
        case 2:
            return {{utf8("Faixa de áudio"), "Ctrl+T", when(open, [this] { addTrack(daw::TrackKind::audio); })},
                    {"Faixa MIDI", "Ctrl+Shift+T", when(open, [this] { addTrack(daw::TrackKind::midi); })},
                    {"Uma faixa por canal de entrada", {}, when(open && !recording, [this] { addChannelTracks(); })},
                    {"Agrupar faixas", "Ctrl+G", when(open, press('G', ctrl)), false, true},
                    {"Desagrupar", "Ctrl+Shift+G", when(open, press('G', ctrlShift))},
                    {utf8("Importar áudio"), {}, when(open && timelineView_, [this] { central_.timeline().importAudio(); })}};
        case 3:
            return {{"Tocar e parar", utf8("Espaço"), when(open, press(juce::KeyPress::spaceKey))},
                    {"Gravar e parar", "R",
                     when(open, act(recording ? TransportBar::Action::stop : TransportBar::Action::record)), recording},
                    {"Loop", {}, when(open && timelineView_, act(TransportBar::Action::loop)), view_.loop.enabled, true},
                    {utf8("Metrônomo"), {}, when(open, act(TransportBar::Action::metronome)), view_.metronome},
                    {"Seguir cursor", {}, act(TransportBar::Action::follow), central_.timeline().follow()},
                    {utf8("Gravar automação"), {}, noEngine}};
        case 4: {
            const bool panel = sessionShown() ? sessionPanelOpen_ : panelOpen_;
            return {{"Session", "Tab", act(TransportBar::Action::session), sessionShown()},
                    {"Timeline", "Tab", act(TransportBar::Action::timeline), timelineView_ && !mixerFull_},
                    {"Mixer em tela cheia", "M", [this] { setMixerFull(!mixerFull_); }, mixerFull_},
                    {"Navegador", "Ctrl+B", act(TransportBar::Action::navigator), navigatorOpen(), true},
                    {"Painel de baixo", {}, act(TransportBar::Action::bottomPanel), !mixerFull_ && panel},
                    {"Editor de clipe", {}, [this] { showClipPanel(); }, !mixerFull_ && panel && panel_.showsClip()},
                    {"Plugins da faixa", {}, when(!mixerFull_, [this] {
                         panel_.showPlugins(true);
                         resized();
                         refresh();
                     })},
                    {"Coluna das faixas", {}, noEngine, true},
                    {"Aproximar", "Ctrl+=", press('=', ctrl), false, true},
                    {"Afastar", utf8("Ctrl+−"), press('-', ctrl)},
                    {"Ajustar largura", "W", press('W', 0, 'w')},
                    {"Ajustar altura", "H", press('H', 0, 'h')}};
        }
        case 5: {
            const auto seek = [this](double beats) {
                reportStatus(backend_.transport().seek(Seconds{beats * 60.0 / view_.tempo}));
                refresh();
            };
            return {{utf8("Ir para o início"), "Home", when(open, [this, seek] {
                         seek(0.0);
                         keyPressed(juce::KeyPress{juce::KeyPress::homeKey});
                     })},
                    {utf8("Ir para o início do loop"), {},
                     when(open && view_.loopKnown, [this, seek] { seek(view_.loop.from.value); })},
                    {"Buscar no navegador", "Ctrl+F", press('F', ctrl), false, true}};
        }
        case kOptionsMenu: {
            // Cada item abre a janela Opções na seção dele (mockup OpMenu).
            const auto row = [this](const char* title, juce::String detail, const char* section) {
                return AppMenuRow{utf8(title), std::move(detail), [this, section] { openOptions(section); }};
            };
            const auto setup = backend_.audioSetup().current();
            const auto rate = setup.ok() ? juce::String::fromUTF8(options::rateLabel(setup.value().sampleRate).c_str())
                                         : juce::String{};
            auto project = row("Projeto", {}, "projeto");
            project.gapBefore = true;
            return {row("Áudio", rate, "audio"), row("MIDI e teclado", {}, "midi"),
                    row("Aparência", ThemeStore::instance().current().name(), "aparencia"),
                    row("Gravação e clipes", {}, "gravacao"), row("Arquivos", {}, "arquivos"),
                    row("Plugins VST", {}, "plugins"), project, row("Sobre", updates_ != nullptr && updates_->fact().state == options::UpdateState::available
                                                  ? utf8("versão nova") : juce::String{DAW_VERSION}, "sobre")};
        }
        default:
            return {{"Atalhos de teclado", {}, [this] { openShortcuts(); }},
                    {"Sobre o PlayRec DAW", {}, [this] { openOptions("sobre"); }}};
    }
}

void MainView::toggleMenu(int menu)
{
    if (openMenu_ == menu) {
        closePopovers();
    } else {
        openMenu(menu);
    }
}

void MainView::openMenu(int menu)
{
    closePopovers();
    refresh();
    openMenu_ = menu;
    menu_.setRows(menuRows(menu));
    menu_.setTopLeftPosition(title_.menuX(menu), kMenuY);
    menu_.setVisible(true);
    menu_.toFront(false);
    title_.setOpenMenu(menu);
    repaint();
}

void MainView::closePopovers()
{
    openMenu_ = -1;
    menu_.setVisible(false);
    title_.setOpenMenu(-1);
    repaint();
}

// Contagem de entrada: a seta ao lado do metrônomo abre as três escolhas do design.
void MainView::openCountInMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel_);
    const std::pair<CountIn, const char*> choices[]{
        {CountIn::off, "Sem contagem"}, {CountIn::oneBar, "1 compasso"}, {CountIn::twoBars, "2 compassos"}};
    for (const auto& [value, label] : choices) {
        menu.addItem(static_cast<int>(value) + 1, label, true, value == view_.countIn);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(bar_.countInButton()),
                       [safe = juce::Component::SafePointer<MainView>{this}](int picked) {
                           if (safe != nullptr && picked > 0) {
                               safe->reportStatus(safe->backend_.transport().setCountIn(static_cast<CountIn>(picked - 1)));
                               safe->refresh();
                           }
                       });
}
}  // namespace daw::ui
