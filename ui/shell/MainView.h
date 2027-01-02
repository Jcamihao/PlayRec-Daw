#pragma once

#include "core/Id.h"
#include "core/PortMapTargets.h"
#include "core/TrackKind.h"
#include "ui/dialogs/Dialogs.h"
#include "ui/options/OptionsModel.h"
#include "ui/update/UpdateModel.h"
#include "ui/dialogs/ExportWindow.h"
#include "ui/stems/StemsWindow.h"
#include "ui/chain/AddMenu.h"
#include "ui/fx/FxView.h"
#include "ui/instrument/DragTag.h"
#include "ui/instrument/InstrumentController.h"
#include "ui/instrument/InstrumentMenu.h"
#include "ui/instrument/InstrumentViews.h"
#include "ui/mixer/EffectsPopup.h"
#include "ui/footer/FooterBar.h"
#include "ui/mixer/BottomPanel.h"
#include "ui/shell/CentralView.h"
#include "ui/shell/menubar/AppMenu.h"
#include "ui/shell/navigator/Navigator.h"
#include <string>
#include "core/ports/IChangeListener.h"
#include "ui/shell/timbres/TimbreDragGhost.h"
#include "ui/shell/timbres/TimbresPanel.h"
#include "ui/shell/TitleRow.h"
#include "ui/shortcuts/ShortcutsView.h"
#include "ui/transport/TransportBar.h"
#include "ui/widgets/Banner.h"
#include "ui/widgets/Scrim.h"
#include "ui/widgets/Toast.h"

#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// Estados que o snapshot mostra sem interação (mesmos do mockup).
enum class Preview { none, menu, unsaved, exporting, error, noInput, exportMenu, exportSetup, exportOrigin, exportMp3, exportCd, exportChoose, exportExists, exportTracks, exportRunning, exportDone, exportFailed, groupOpen, groupCollapsed, groupMenu, colourTrack, colourClip, timelineEmpty, heights, selection, panelClosed, mixerFull, mixerSolo, mixerFullSolo, mixerFullGroup, mixerFullGroupShut, mixerFullEmpty, session, sessionMidi, sessionMenu, sessionColour, sessionMany, sessionEmpty, autoW, autoH, autoWH, iconTrack, autoLane, autoLaneTall, trackMenu, zoomOut, zoomOutLong, fxChain, fxWindow, effectList, mixerFullEffects, instrumentMenu, instrumentPick, instrumentList, instrumentDrag, instrumentDragNew, instrumentMixerLoading, instrumentMixerFailed, instrumentSearch, instrumentNotFound, instrumentLoading, instrumentSlow, instrumentFailed, noticePlaced, noticeRemoved, noticeFailed, noticeAudio, timbreNavegador, timbreNavBusca, timbreNavFavoritos, timbreNavNada, timbreNavVazio, timbreNavAusente, timbreSalva, timbreSalvaIgual, timbreTroca, timbreTrocaAusente, timbreApaga, timbreMinimaSalva, timbreMinimaTroca, timbreMenu, timbreRenomeia, timbreFaixa, timbreFaixaAlterada, timbreFaixaAusente, timbreFaixaMenu, timbreArrasta, timbreSoltaMixer, timbreSoltaCheio, timbreSoltaSession, timbreSoltaNao, timbreMixer, timbreAplicado, timbreTema, timbreAlturas, timbreMinima, timbreTiraMenu, editClip, editClips, editEmpty, editNotice, editPasted, shortcuts, editRecording, editCutNotice, editCut, editJoined, editClipsMin, editClipsTheme, editTracksMin, editMarkMin, clipAudio, clipMidi, clipEmpty, navSamples, navLargura, navEstreito, navTodos, navPlugins, navInstrumentos, navEfeitos, navClipes, navProjetos, navLugar, navSemResultado, navVazio, navMenu, stemsJanela, stemsQuatro, stemsSemModelo, stemsSemFission, stemsGravando, stemsSeparando, stemsPausa, stemsPronto, stemsMemoria, stemsDisco, stemsAudio, stemsBateria, stemsVoz, stemsGuitarra, stemsRodape };

class Updates;
class OptionsController;
class UpdateWindow;

// Tela inteira: título, barra de transporte, área central e as camadas de diálogo.
// Todo estado vem das portas do Backend; a interface só guarda o que é de tela (vista, menus).
class MainView : public juce::Component,
                 private juce::Timer,
                 private juce::ChangeListener,
                 private IChangeListener {
public:
    explicit MainView(Backend& backend);
    ~MainView() override;

    void start();                        // liga o refresco e o teclado
    void openProjectFile(const juce::File& file);  // diálogo Abrir ou arquivo passado na linha de comando
    void requestQuit();                  // janela fechando: pergunta antes se há alterações
    void checkForUpdates(bool manual);   // manual: abre Opções > Sobre
    void openOptions(const std::string& section = {});  // vazio: a última seção usada
    void closeOptions();
    void startUp(bool openedFile);       // o que as preferências pedem ao abrir o app (não no snapshot)
    void openUpdate();                   // janela de atualização
    void closeUpdate();
    bool asking() const { return modal_ != nullptr; }  // uma pergunta está na tela
    void showUpdateDemo(const std::string& installed, update_window::Screen screen);  // só o snapshot
    // só para o snapshot: a janela Opções com fatos de exemplo, sem tocar nas preferências
    void showOptionsDemo(const std::string& section, options::Facts facts, const std::string& openList);
    void applyPreview(Preview preview);  // só para o snapshot
    SessionView& session() { return central_.session(); }  // só para o snapshot
    TimelineView& timeline() { return central_.timeline(); }  // só para o snapshot
    // estado de placa e transporte de exemplo (sem dispositivo aberto); só para o snapshot
    void setDemoTransport(std::function<void(TransportView&)> demo, const juce::String& device)
    {
        demoTransport_ = std::move(demo);
        footer_.setDemoDevice(device);
    }
    BottomPanel& bottomPanel() { return panel_; }               // só para o snapshot

    void setSmallScreen(bool small);     // janela menor que o design: navegador começa recolhido
    void setNavigatorOpen(bool open);    // escolha do usuário (botão ou Ctrl+B)
    // largura do navegador aberto (240..460); persist grava nas preferências (só ao soltar a borda)
    void setNavigatorWidth(int width, bool persist);
    void setTimelineHeaderWidth(int width);  // só para o snapshot: não grava
    void togglePanel();                  // painel inferior (mixer) aberto ou recolhido
    void showPanelPart(bool plugins);  // botões Mixer e Plugins do rodapé
    void showClipPanel();              // botão Clipe do rodapé
    void openClipEditor(Id clip);      // duplo clique, menu "Abrir no editor" e Session
    void setMixerFull(bool full);        // mixer em tela cheia (aba Mixer)
    void openEffect(Id effect);          // janela flutuante de um efeito nativo
    void closeEffect();
    // menu "Adicionar efeito" e lista de efeitos de um canal, numa camada sobre a tela
    void showAddEffect(Id track, juce::Component& source, juce::Rectangle<int> area);
    void showEffectList(Id track, juce::Component& source, juce::Rectangle<int> area);
    void showInstrumentMenu(Id track, juce::Point<int> at, const juce::String& query = {});  // at: desta tela
    void closeOverlay();

    std::function<void()> onQuitAllowed;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    juce::Rectangle<int> restoreBounds_;  // tamanho antes de maximizar
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    void refresh();
    void applyThemeColours();
    void reportStatus(const daw::Status& status);
    void handleAction(TransportBar::Action action);
    void tapTempo();
    void openQuantiseMenu();    // quantização de lançamento: nenhuma, tempo ou compasso
    bool sessionShown() const;
    bool navigatorOpen() const { return navigatorChoice_.value_or(!smallScreen_); }

    // barra de menus (ui/shell/menubar/MainViewMenus.cpp)
    std::vector<AppMenuRow> menuRows(int menu);
    void toggleMenu(int menu);
    void openMenu(int menu);
    void openCountInMenu();
    void closePopovers();

    void requestNew();
    void newProject();
    void addTrack(daw::TrackKind kind);
    void addChannelTracks();  // uma faixa por canal de entrada ainda sem faixa
    void requestOpen();
    void chooseOpenPath();
    // Sem título abre "salvar como" (assíncrono); "then" só roda se gravou.
    void saveProject(std::function<void()> then = {}, bool saveAs = false);
    void startSave(const juce::File& path, bool overwrite, std::function<void()> then);
    void runIfSaved(std::function<void()> action);
    void showUnsaved(std::function<void()> action);
    OptionsController& options();
    Updates& updates();
    void announceUpdate();
    void refreshUpdate();
    void optionsTick();          // cópia automática, janelas de plugin, fim do scan, Opções
    void autosave();
    void openExport();          // Arquivo > Exportar áudio
    void abortExport();         // o projeto vai mudar, fechar, ou a janela vai sair
    void showExportExample(ExportWindow::Preview preview);  // snapshot
    // Separar Stems e Detalhar (ui/stems)
    void openStems(Id clip);
    void openDetail(Id track);
    void reopenStems();
    void reopenStemsFailure();
    void showStems(std::unique_ptr<StemsWindow> window);
    void showStemsExample(StemsWindow::Kind kind, std::optional<StemsWindow::Preview> preview);  // snapshot
    void stemsTick();  // rodapé e aviso de pronto ou falha
    StemsWindow* stemsWindow() const { return dynamic_cast<StemsWindow*>(modal_.get()); }
    StemState stemsSeen_ = StemState::idle;
    ExportWindow* exportWindow() const { return dynamic_cast<ExportWindow*>(modal_.get()); }
    void applyInstrumentPreview(Preview preview);
    void applyNavigatorPreview(Preview preview);
    void placeInstrument(const InstrumentChoice& choice);   // na faixa escolhida (ou numa nova)
    void createInstrumentTrack(const InstrumentChoice& choice);
    void dragInstrument(const InstrumentChoice& choice, juce::Point<int> screen, bool released);
    void dragEffect(const nav::Row& row, juce::Point<int> screen, bool released);
    void insertRow(Id track, const nav::Row& row);  // efeito nativo ou plugin no fim da cadeia
    void updateMeters();
    juce::uint32 lastSpaceMs_ = 0;  // último toque na barra de espaço
    void showChainFor(Id track);                    // seleciona a faixa e abre a aba Plugins
    std::optional<Id> chainTrackAt(juce::Point<int> at);  // o ponto está na aba Plugins
    DropSpot instrumentSpot(juce::Point<int> at);           // at: desta tela
    DragTag dragTag_;

    void openShortcuts();  // Atalhos de teclado: tela cheia sobre o app
    void closeShortcuts();
    void showModal(std::unique_ptr<juce::Component> component);
    void projectChanged() override;  // marca os timbres para reler (nunca a cada quadro)
    void syncTimbreTrack();
    void applyTimbre(const std::string& id);
    void applyTimbre(const std::string& id, Id track);
    std::optional<Id> dropTrackAt(juce::Point<int> at);  // faixa sob o ponto (timeline, mixer ou Session)
    void showDropTrack(std::optional<Id> track, juce::Point<int> at);
    bool pointerOn(const juce::Component& component, juce::Point<int> at) const;
    void dragTimbre(const std::string& id, const juce::String& name, juce::Point<int> at);
    void endTimbreDrag();
    void showTimbreMenu(Id track, juce::Component& source, juce::Rectangle<int> area);
    void commitTimbre(const std::string& id, Id track);
    void saveTimbre(const std::optional<std::pair<std::string, Id>>& then = std::nullopt);
    void saveTimbreOf(Id track, const std::optional<std::pair<std::string, Id>>& then = std::nullopt);
    void askDeleteTimbre(const std::string& id);
    void startMapping();
    juce::String trackNameOf(Id track) const;
    void closeModal();
    void applyTimbrePreview(Preview preview);  // cenas timbre-* do snapshot (navegador e diálogos)

    Backend& backend_;
    InstrumentController instrumentController_{backend_};
    // Mapa de controles MIDI e teclas (mapas.txt ao lado das preferências).
    std::unique_ptr<PortMapTargets> mapTargets_;
    std::unique_ptr<MapRouter> mapRouter_;
    std::unique_ptr<Updates> updates_;
    std::unique_ptr<OptionsController> options_;
    std::unique_ptr<UpdateWindow> updateWindow_;
    std::string updateKey_;  // o que a janela de atualização está mostrando
    juce::uint32 lastCopyMs_ = 0;
    std::optional<Id> windowsTrack_;  // faixa cujas janelas de plugin estão à mostra
    bool scanWasRunning_ = false;
    Toast toast_;
    juce::LookAndFeel_V4 lookAndFeel_;
    TitleRow title_;
    TransportBar bar_;
    Navigator navigator_;
    bool timbresDirty_ = true;
    TimbreDragGhost timbreGhost_;
    std::optional<Id> dragTarget_;  // última faixa sob o arrasto, e a dica dela (preview só quando muda)
    juce::String dragHint_;
    std::unique_ptr<TimbresPanel> timbres_;  // categoria Timbres do navegador; depois do navegador (sai antes dele)
    CentralView central_{backend_};
    BottomPanel panel_{backend_, central_.timeline()};
    // medidores a 30 Hz; o resto da tela segue no tique de 10 Hz
    juce::TimedCallback meterTimer_{[this] { updateMeters(); }};
    FooterBar footer_{backend_, central_.timeline()};
    Banner statusBanner_{Banner::Kind::status};
    Banner errorBanner_{Banner::Kind::alert};
    AppMenu menu_;
    std::unique_ptr<FxGlue> effectWindow_;
    std::unique_ptr<InstrumentView> instrumentWindow_;  // Drum rack ou Sampler SFZ em janela
    bool openInstrument(Id instrument);
    std::unique_ptr<juce::Component> overlay_;  // menu ou lista de efeitos aberta
    Scrim scrim_;
    std::unique_ptr<juce::Component> modal_;
    std::unique_ptr<ShortcutsView> shortcuts_;
    std::vector<std::unique_ptr<juce::Component>> retired_;  // destruídos no próximo tique (não dentro do próprio clique)
    std::unique_ptr<juce::FileChooser> chooser_;
    TransportView view_;
    std::function<void(TransportView&)> demoTransport_;
    bool timelineView_ = true;
    int openMenu_ = -1;
    bool forcedNoInput_ = false;
    bool noInputDismissed_ = false;
    bool smallScreen_ = false;
    int navWidth_ = Navigator::kWidth;  // largura pedida pelo usuário; a janela pode mostrar menos
    bool sessionPanelOpen_ = true;  // mockup Session: o painel de baixo leva o Mixer
    bool panelOpen_ = true;
    bool mixerFull_ = false;  // tela cheia do mixer (mockup MixerTela): sem timeline
    std::optional<bool> navigatorChoice_;
    juce::TooltipWindow tooltips_{this, 600};
    std::vector<double> taps_;
};
}  // namespace daw::ui

