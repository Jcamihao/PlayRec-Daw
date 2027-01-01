#pragma once

#include "core/Id.h"
#include "core/Status.h"
#include "ui/fx/FxView.h"
#include "ui/instrument/InstrumentCard.h"
#include "ui/instrument/InstrumentController.h"
#include "ui/instrument/InstrumentView.h"
#include "ui/widgets/KeyButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
class TimelineView;

// Aba Plugins do painel inferior: a cadeia de efeitos da faixa selecionada, da esquerda para a direita.
class ChainView : public juce::Component, private juce::Timer {
public:
    ChainView(Backend& backend, TimelineView& timeline);
    void refresh();
    std::optional<Id> track() const { return hasTrack_ ? std::optional<Id>{track_} : std::nullopt; }  // faixa da cadeia
    void setInstrumentController(InstrumentController* controller) { controller_ = controller; }
    void openTimbreMenu();  // o mesmo que clicar no ícone da tira (snapshot)

    std::function<void(const daw::Status&)> onStatus;
    std::function<void()> onChanged;
    std::function<void(Id effect)> onOpen;
    std::function<void(Id track, juce::Component& button)> onAddMenu;  // "+ Adicionar efeito"
    // menu de instrumento da faixa, ancorado no ponto "at" de source
    std::function<void(Id track, juce::Component& source, juce::Point<int> at)> onInstrumentMenu;
    std::function<void(Id track, juce::Component& source, juce::Rectangle<int> area)> onTimbreMenu;  // ícone na tira
    std::function<void(Id track)> onSaveTimbre;                        // "Salvar como timbre" no fim da cadeia

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void rebuild();
    void layout();
    void shift(Id effect, int delta);
    void pieceDrag(Id effect, int phase, juce::Point<int> at);  // arrasto da peça pelo cabeçalho
    void showRisk(int to);                                       // risco vertical onde a peça cai

    Backend& backend_;
    TimelineView& timeline_;
    juce::Viewport viewport_;
    juce::Component content_;
    struct DropZone : juce::Component {
        void paint(juce::Graphics& g) override;
    };
    DropZone zone_;
    juce::TextButton add_;
    KeyButton saveTimbre_{"Salvar como timbre"};
    std::unique_ptr<juce::Component> timbreIcon_;  // botão na tira: ícone do timbre, asterisco se mudou
    std::vector<std::unique_ptr<juce::Component>> pieces_;
    std::vector<std::unique_ptr<juce::Component>> handles_;  // borda direita de cada efeito: arrastar alarga
    std::map<Id, int> extraWidth_;                          // largura extra por efeito, enquanto o app está aberto
    bool resizing_ = false;
    std::vector<std::unique_ptr<juce::Component>> retired_;  // a peça pode estar chamando: morre no próximo tique
    std::string signature_;
    Id track_ = 0;
    bool hasTrack_ = false;
    int trackNumber_ = 0;
    std::unique_ptr<InstrumentView> instrument_;  // sempre a primeira peça; fora de pieces_ (não se move)
    int firstPieceX() const;
    juce::Component* firstPiece() const;
    std::unique_ptr<InstrumentCard> makeCard();  // sem instrumento, VST ou carga; nulo nas faixas de áudio
    std::unique_ptr<InstrumentCard> card_;       // no lugar de instrument_
    InstrumentController* controller_ = nullptr;
    bool midi_ = false;
    juce::String trackName_;
    juce::Colour trackColour_;
    bool pieceDrag_ = false;  // há peça sendo arrastada
    int pieceFrom_ = -1;      // índice da peça arrastada antes do arrasto
    int pieceTo_ = -1;        // índice de destino previsto
    int pieceGrab_ = 0;       // distância do ponto pego até a borda esquerda da peça
    Id pieceId_ = 0;
    std::unique_ptr<juce::Component> risk_;
};

// Nome, número e cor de uma faixa (etiqueta da janela de efeito).
struct TrackTag {
    Id track = 0;
    int number = 0;
    juce::String name;
    juce::Colour fill, ink;
};
TrackTag trackTagOf(Backend& backend, Id track);
}  // namespace daw::ui
