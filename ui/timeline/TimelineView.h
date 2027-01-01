#pragma once

#include "core/LevelInfo.h"
#include "ui/stems/StemsBar.h"

#include "ui/timeline/EditRules.h"

#include "core/Automation.h"
#include "core/Id.h"
#include "core/MonitorMode.h"
#include "core/Status.h"
#include "core/TrackKind.h"
#include "ui/timeline/TimelineShapes.h"
#include "ui/timeline/TimelineZoom.h"
#include "ui/widgets/Tint.h"

#include "core/InstrumentChoice.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace daw {
class Backend;
}

#include "ui/timeline/TimelinePopups.h"

namespace daw::ui {
class Notice;
class TimelineBody;

// Timeline (tela de faixas): régua no topo e, abaixo, uma linha por faixa e por grupo, com clipes.
// Medidas e cores do mockup Faixas.dc.html; tudo vem das portas do Backend. Sem backend = desabilitado.
class TimelineView : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    // Cor de faixa ou clipe: token do tema (paleta padrão) ou cor escolhida pelo usuário.
    using Tint = daw::ui::Tint;

    struct ClipPaint {
        Id id = 0;
        double startBars = 0.0;
        double lengthBars = 0.0;
        juce::String name;
        Tint tint;
        bool muted = false;
        bool selected = false;
        int lane = 0;  // faixa filha (só no resumo do grupo recolhido)
        ShapePath shape;    // notas (MIDI) ou a onda de desenho do snapshot
        bool audio = false;  // sem shape: a onda real do arquivo é pedida na pintura
    };
    // Só o snapshot: onda do design no lugar da real (os clipes de exemplo são silêncio).
    static inline bool designWaves = false;

    struct LevelPaint {
        double levelDb = -100.0;
        double peakDb = -100.0;
    };

    enum class RowType { track, group };

    // Timbre de uma faixa, para a linha do cabeçalho e o menu "Timbre". attached = a faixa usa um timbre; empty = sem plugins.
    struct TimbreMark {
        juce::String name;
        bool attached = false;
        bool modified = false;
        bool missing = false;
        bool empty = false;
    };
    enum class TimbreAction { update, saveNew, revert, choose, detach };

    struct RowPaint {
        std::optional<TimbreMark> timbre;  // nullopt = a faixa não tem timbre
        Id id = 0;
        RowType type = RowType::track;
        TrackKind kind = TrackKind::audio;
        juce::String name;
        int number = 0;  // número da faixa (grupos não têm)
        Tint tint;
        bool muted = false;
        bool solo = false;
        bool armed = false;
        MonitorMode monitor = MonitorMode::off;  // monitor de entrada
        std::optional<std::string> icon;         // ícone da faixa ou do grupo (id do catálogo)
        std::optional<AutomationTarget> autoTarget;  // alvo mostrado na linha de automação; nullopt = sem linha
        juce::String autoName;                       // nome do alvo ("Volume", "Pan", ...)
        std::vector<AutomationPoint> autoPoints;     // pontos do alvo, em ordem de tempo
        double autoBase = 0.5;  // valor atual do alvo: onde fica a linha sem pontos
        bool autoVol = false;   // Volume tem pontos (losango no dB)
        bool autoPan = false;   // Pan tem pontos (losango no pan)
        bool noInput = false;                    // sem canal de entrada aberto na placa (monitor apagado)
        bool hasInput = false;
        juce::String input;
        double gainDb = 0.0;
        double pan = 0.0;
        LevelPaint level;
        std::vector<ClipPaint> clips;    // clipes da faixa (ou o resumo do grupo aberto)
        std::vector<ClipPaint> summary;  // grupo recolhido: clipes das faixas filhas
        std::optional<Id> group;         // grupo do nível de cima
        bool child = false;
        bool lastChild = false;
        int mode = 1;                    // altura: 0 recolhida (32 px), 1 normal, 2 expandida
        bool shut = false;               // grupo com as faixas escondidas
        bool removing = false;           // saindo (animação); sem clique
        float full = 0.0f;               // altura cheia, para a opacidade de quem sai
        int childCount = 0;
        float targetH = 0.0f;            // altura de destino (0 = escondida)
        float shown = 0.0f;              // altura atual, animada
        bool selected = false;
        int load = 0;  // instrumento: 0 nada, 1 carregando, 2 não abriu
    };

    enum class Overlay { none, colourTrack, iconTrack, autoMenu, colourClip, inputMenu, timbreMenu };
    // Cenas do snapshot: estado final, sem animação (ver applyScene).
    enum class Scene { none, groupOpen, groupCollapsed, groupMenu, colourTrack, colourClip, heights, selection, autoW, autoH, autoWH, iconTrack, trackMenu, zoomOut, timbreMenu, timbreAlturas, editClip, editClips, editEmpty, editNotice, editPasted, editRecording, editCutNotice, editCut, editJoined, editClipsMin, editClipsTheme, editTracks, editMark };

    explicit TimelineView(Backend& backend);
    ~TimelineView() override;

    // onde o instrumento arrastado cai; ponto nas coordenadas desta tela
    DropSpot dropSpotAt(juce::Point<int> at) const;

    void refresh();  // relê as portas, recalcula alturas e repinta
    const TimbreMark* timbreMark(Id track) const;  // nullptr = sem informação
    std::vector<MenuPanel::Item> timbreMenuItems(Id track);  // menu "Timbre" (faixa e tira da cadeia)
    // Arrasto de timbre: faixa (não grupo) sob o ponto, em coordenadas desta view, e o contorno de quem recebe.
    std::optional<Id> trackAt(juce::Point<int> at) const;
    void setDropTrack(std::optional<Id> track);
    void setTimbreMarks(std::map<Id, TimbreMark> marks);  // o MainView empurra os timbres das faixas no refresh
    std::function<void(Id, TimbreAction)> onTimbreAction;  // ações do menu "Timbre" (quem faz é o MainView)
    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;

    // Corpo e snapshot
    Backend& backend() { return backend_; }
    const std::vector<RowPaint>& rows() const { return rows_; }
    float cursorBars() const { return cursorBars_; }
    bool loopOn() const { return loopOn_; }
    float loopFromBars() const { return loopFrom_; }
    float loopToBars() const { return loopTo_; }
    float linha() const { return linha_; }
    bool groupShut(Id group) const { return collapsedGroups_.count(group) > 0; }  // mixer usa o mesmo estado
    float bodyHeight() const;
    std::optional<Id> selectedRow() const { return selectedRow_; }
    const std::set<Id>& markedTracks() const { return marked_; }  // faixas marcadas (Ctrl e Shift somam)
    std::optional<Id> selectedClip() const { return selectedClip_; }
    bool pastedClip(Id clip) const { return pastedClips_.count(clip) > 0; }    // selo "Colado" (2,5 s)
    bool pastedTrack(Id track) const { return pastedTracks_.count(track) > 0; }  // selo "Nova" (2,5 s)
    void selectRow(Id row, const juce::ModifierKeys& mods);
    void clearSelection();
    // Automação: escolhe o alvo da linha; cria, move e apaga pontos (desfazer no backend).
    void selectAutoTarget(Id track, std::optional<AutomationTarget> target);
    int addAutoPoint(Id track, const AutomationTarget& target, double beats, double value);
    int moveAutoPoint(Id track, const AutomationTarget& target, int index, double beats, double value, bool continuing);
    void selectAutoPoint(Id track, int index);
    void dropAutoPoint();
    bool removeSelectedAutoPoint();  // false: nada escolhido à vista
    int selectedAutoPoint(Id track) const { return autoPointTrack_ && *autoPointTrack_ == track ? autoPointIndex_ : -1; }
    void visibilityChanged() override;

    // arquivos de áudio arrastados do Explorer
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    // largura da coluna de cabeçalhos (310..480); persist grava nas preferências (ao soltar a borda)
    float headerWidth() const { return headerW_; }
    float headerX() const;  // x da coluna de cabeçalhos (à direita da área de clipes)
    void setHeaderWidth(float width, bool persist);

    // zoom e rolagem horizontal (compassos); a área de clipes fica à direita do cabeçalho
    float areaWidth() const;               // largura da área de clipes, em px
    float xOfBars(double bars) const;      // x na tela (cabeçalho incluído) do compasso
    double barsAtX(float x) const;         // compasso sob x (x na tela)
    double barsPerPixel() const;           // compassos por px na área de clipes
    double visibleBars() const { return zoom_.visibleBars(); }
    // só para o snapshot: compassos na vista e níveis de exemplo por nome de faixa ("" = master)
    void setDemo(double bars, std::map<juce::String, LevelPaint> levels)
    {
        demoBars_ = bars;
        demoLevels_ = std::move(levels);
    }
    double scrollBars() const { return zoom_.scrollBars(); }
    // Ctrl (zoom) ou Shift (rolagem) com a roda: true se consumiu o evento; campo de texto fica com a roda
    bool wheelZoomOrScroll(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel);
    // W (largura: zoom do compasso 1 ao fim do último clipe) e H (altura: faixas divididas pela área)
    bool autoWidth() const { return autoW_; }
    bool autoHeight() const { return autoH_; }
    void toggleAutoWidth();
    void toggleAutoHeight();

    // Seguir a agulha (ligado de fábrica): rolar à mão suspende até o próximo play ou clique no botão.
    bool follow() const { return follow_; }
    void setFollow(bool follow);
    void showStart() { scrollStart(); }

    std::function<void(const daw::Status&)> onStatus;  // erros das portas vão para o aviso da casca
    // instrumento da faixa: estado de carga, menu (ponto desta tela) e abrir a cadeia
    std::function<const InstrumentLoad*(Id track)> instrumentLoad;
    std::function<void(Id track, juce::Point<int> at)> onInstrumentMenu;
    std::function<void(Id track)> onShowChain;
    std::function<void(Id clip)> onOpenEditor;  // duplo clique no clipe e "Abrir no editor"

    void setMute(Id track, bool muted);
    void setMonitor(Id track, MonitorMode mode);
    void setSolo(Id track, bool solo);
    void arm(Id track, bool armed);
    bool setGain(Id track, double db, bool continuing);
    bool setPan(Id track, double pan, bool continuing);
    void resetPeak(Id track);
    void resetAllPeaks();
    void updateLevels(const std::vector<LevelInfo>& levels);  // só os medidores, a 30 Hz
    void resizeTrack(Id track, float height);
    void moveToGroup(Id track, std::optional<Id> group);
    void openMenu(Id row);  // menu da faixa, do grupo ou da seleção
    void groupSelection();
    void ungroupSelection();
    void removeSelection();
    void selectClip(std::optional<Id> clip);
    void toggleClipMark(Id clip);  // Ctrl+clique: marca ou desmarca clipes de áudio
    void selectAllTracks();        // Ctrl+A: marca todas as faixas
    std::optional<Id> selectedTrack() const;  // faixa selecionada (não grupo)
    std::vector<Id> clipSelection() const;    // marcados, mais o selecionado

    // Edição (TimelineEdit.cpp). A marca de corte é uma só: o ponto do último clique, no passo de 1 tempo.
    struct Mark {
        Id track = 0;
        double bars = 0.0;
    };
    std::optional<Mark> mark() const { return mark_; }
    void setMark(Id track, double bars);
    void noteClipClick(Id clip, double bars);
    void clickLane(Id track, double bars, bool popup);
    // Menu de botão direito com o canto no ponto `at` (coordenadas da tela da timeline).
    void openContextMenu(edit::MenuCase kind, Id target, juce::Point<int> at);
    void showNotice(edit::Notice kind, const std::string& names = {});
    void closeNotice();
    bool noticeOpen() const { return notice_ != nullptr; }
    void copySelection();       // Ctrl+C
    void cutSelection();        // Ctrl+X: só clipe de áudio
    void pasteAtMark();         // Ctrl+V
    void splitAtMark();         // Ctrl+E
    void joinSelection();       // Ctrl+J
    void duplicateSelection();  // Ctrl+D
    void deleteSelection();     // Del
    void markPasted(const std::vector<Id>& clips, const std::vector<Id>& tracks, double ms = edit::kPastedBadgeMs);  // selos

    // Ações da tela
    void addTrack(TrackKind kind);
    void importAudio();
    void toggleGroupCollapsed(Id group);
    void toggleTrackCollapsed(Id track);
    void beginRename(Id track);
    void removeTrack(Id track);
    void moveClip(Id clip, Id track, double startBars);
    void ungroupTrack(Id track);
    void openOverlay(Overlay kind, Id target);
    void openStemsDialog(Id clip);  // "Separar Stems": janelinha de opções sobre a timeline
    void applyScene(Scene scene);
    void closeOverlay(juce::Component* which = nullptr);  // nullptr = todas as camadas
    bool overlayOpen() const { return !overlays_.empty(); }

    static bool animationsEnabled();
    static void setAnimationsEnabled(bool enabled);

    // alturas animadas (chamadas pelo corpo)
    float rowTop(std::size_t index) const;
    int indexOfRow(Id id) const;

private:
    struct Anim {
        float from = 0.0f;
        float to = 0.0f;
        double start = 0.0;
        double duration = 0.0;
        bool outCurve = false;
    };

    class HeaderEdge;

    enum class OvDrag { none, left, right, move };
    void paintOverview(juce::Graphics& g);
    void paintBarRuler(juce::Graphics& g);
    void paintMaster(juce::Graphics& g);
    void paintTimeRuler(juce::Graphics& g);
    void beginOverview(float x);
    bool onRuler(juce::Point<float> at) const;  // régua de compassos ou de tempo
    void seekAt(float x, const juce::ModifierKeys& mods);
    bool seeking_ = false;
    bool follow_ = true;
    bool followHeld_ = false;
    bool rolling_ = false;  // tocando ou gravando no último refresh
    void followCursor();
    void dragOverview(float x);
    OvDrag ovDrag_ = OvDrag::none;
    float ovStartX_ = 0.0f;
    double ovStartScroll_ = 0.0;
    bool masterOk_ = false;
    double masterDb_ = -100.0;
    LevelPaint masterLevel_;
    double demoBars_ = 0.0;  // 0 = sem exemplo
    std::map<juce::String, LevelPaint> demoLevels_;
    Id masterId_ = 0;
    double bpm_ = 120.0;
    bool masterDrag_ = false;
    bool masterCont_ = false;
    float masterStartY_ = 0.0f;
    double masterStartDb_ = 0.0;
    juce::Rectangle<float> masterVol_;
    juce::Rectangle<float> masterPeak_;

    void timerCallback() override;
    float animated(const Anim& anim, double now) const;
    void report(const daw::Status& status);
    void zoomView(double factor, double anchor);  // anchor: fração da área (0 esquerda, 1 direita)
    void zoomByKey(double factor);                 // agulha visível fica parada; senão, o centro
    void scrollView(double bars);
    void applyView();
    void scrollStart();   // Home: vai ao início
    void applyWidthFit(); // W: vista do compasso 1 ao fim do último clipe
    std::vector<Id> selection() const;  // faixas marcadas, na ordem da tela
    std::vector<Id> trackSelection() const;  // as de `selection` que não são grupo
    bool isRecording() const;
    bool blockedByRecording();  // gravando: mostra o aviso e devolve true
    bool editKey(const juce::KeyPress& key);
    void runMenuAction(edit::Action action, Id target);
    void chooseClips(const std::vector<Id>& clips);
    void chooseTracks(const std::vector<Id>& tracks);
    void placeNotice();
    void applyEditScene(Scene scene);  // só para o snapshot
    void startAnimation(Id id, float from, float to, double durationMs);
    void showOverlay(std::unique_ptr<juce::Component> component, juce::Point<int> at);
    juce::String clipName(Id clip) const;
    int indexOfClipRow(Id clip) const;
    int clipMenuX(Id clip) const;  // x do fim do clipe (seletor de cor)
    void beginRenameEditor(Id track, juce::Rectangle<int> area);
    void finishRename(bool commit);
    void chooseFile();
    // sem faixa de destino (ou destino que não é de áudio) cria uma com o nome do arquivo
    void importFile(const juce::File& file, std::optional<Id> track, double bars);

    Backend& backend_;
    std::unique_ptr<ui::StemsBar> stemsBar_;  // progresso da separação, canto inferior direito
    std::vector<RowPaint> rows_;
    std::set<Id> collapsedGroups_;
    std::map<Id, int> modes_;
    std::set<Id> marked_;  // faixas selecionadas (Ctrl e Shift somam)
    Id overlayTarget_ = 0;
    juce::String drawn_;  // o que está na tela; só repinta quando muda
    std::map<Id, Anim> anims_;
    std::set<Id> known_;
    bool firstRefresh_ = true;
    float linha_ = draw::kLinha;
    std::optional<Id> selectedRow_;
    std::optional<Id> selectedClip_;
    std::optional<Id> autoPointTrack_;  // ponto selecionado (Delete apaga)
    int autoPointIndex_ = -1;
    double autoPointBeats_ = 0.0;  // confere se o índice ainda é o mesmo ponto (desfazer troca a lista)
    std::set<Id> clipMarks_;       // clipes marcados com Ctrl+clique
    std::set<Id> pastedClips_;     // colados ou duplicados: selo "Colado" até pastedUntil_
    std::set<Id> pastedTracks_;    // faixas coladas ou duplicadas: selo "Nova"
    double pastedUntil_ = 0.0;     // ms (contador do juce::Time)
    std::optional<Mark> mark_;
    std::unique_ptr<Notice> notice_;
    std::vector<std::unique_ptr<juce::Component>> overlays_;
    Id renameTarget_ = 0;
    std::unique_ptr<juce::TextEditor> rename_;
    std::unique_ptr<juce::FileChooser> chooser_;

    juce::Viewport viewport_;
    std::unique_ptr<TimelineBody> body_;
    std::unique_ptr<HeaderEdge> edge_;
    std::map<Id, TimbreMark> timbreMarks_;
    std::optional<Id> dropTrack_;
    float headerW_ = draw::kHeaderDefaultW;     // largura em uso (limitada pela janela)
    float headerPref_ = draw::kHeaderDefaultW;  // largura pedida pelo usuário
    float cursorBars_ = 0.0f;
    bool loopOn_ = false;
    float loopFrom_ = 0.0f;
    float loopTo_ = 0.0f;
    juce::Rectangle<float> addButton_;
    juce::Rectangle<float> importButton_;
    TimelineZoom zoom_;
    double extentBars_ = TimelineZoom::kDefaultBars;  // fim do último clipe mais folga
    double lastEndBars_ = 0.0;     // fim do último clipe (compassos), sem folga
    bool autoW_ = false;           // W ligado: some quando há zoom ou rolagem
    bool autoH_ = false;           // H ligado: faixas dividem a área visível
    double antesIni_ = 0.0;        // zoom de antes do W (volta ao apagar)
    double antesVis_ = TimelineZoom::kDefaultBars;
    std::map<Id, int> antesModes_; // alturas de antes do H
    int lastFitH_ = -1;            // altura da área na última conta do H
    juce::Rectangle<float> wButton_;
    juce::Rectangle<float> hButton_;

    std::map<Id, float> targets_;
    friend class TimelineBody;
};
}  // namespace daw::ui
