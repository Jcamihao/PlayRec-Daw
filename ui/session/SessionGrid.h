#pragma once

#include "ui/mixer/MixerPaint.h"
#include "ui/session/SessionModel.h"
#include "ui/timeline/TimelinePopups.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// Grade da Session (mockup Grade.dc.html): cabeçalho de faixas e cenas, slots, canais embaixo e master.
// Herda da base do mixer: faders, pans, picos e M/S/R passam pelo mesmo caminho do mixer (um arrasto = um desfazer).
// O cabeçalho, a faixa de canais e as cenas ficam fixos ao rolar, como o position: sticky do design.
class SessionGrid : public mixer::MixerSurface {
public:
    enum class Popup { none, midi, menu, colour };

    explicit SessionGrid(Backend& backend);
    ~SessionGrid() override;

    void setModel(session::SessionModel model);
    const session::SessionModel& model() const { return model_; }
    juce::Point<int> contentSize(int visibleWidth, int visibleHeight) const;  // tamanho do conteúdo com a rolagem

    // Abre um menu de slot (snapshot e atalho): faixa pela posição na lista, cena e a ação.
    void openPopup(int trackIndex, int scene, Popup popup);
    void closePopups();
    bool popupOpen() const { return popup_ != Popup::none || picker_ != nullptr; }
    bool handleKey(const juce::KeyPress& key);  // Esc fecha o menu; Del apaga o clipe do menu aberto
    // Arrasto de timbre: coluna de faixa sob o ponto (fora da coluna de cenas) e o contorno de quem recebe.
    std::optional<Id> trackAt(juce::Point<int> at) const;
    void setDropTrack(std::optional<Id> track);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    std::function<void(Id clip)> onOpenEditor;  // "Abrir no piano roll"

    void setView(juce::Rectangle<int> area) { view_ = area; }  // trecho visível do conteúdo (coordenadas do conteúdo)

protected:
    void onClick(const mixer::MixHit& hit) override;
    bool setGain(const mixer::MixHit& hit, double db, bool continuing) override;
    bool setPan(const mixer::MixHit& hit, double pan, bool continuing) override;

private:
    enum class Act { slot, sceneLaunch, stopTrack, stopAll, midiDuration, midiCreate, midiCancel, menuColour, menuBack, menuDelete, menuEdit, swallow };
    struct Action {
        juce::Rectangle<float> area;
        Act act;
        Id track = 0;
        int scene = -1;
    };

    void clickSlot(Id track, int scene, bool popupTrigger);
    void importInto(Id track, int scene);
    void openColourPicker(Id track, int scene);
    void closeColourPicker();
    void deletePopupClip();
    const Action* actionAt(juce::Point<float> at) const;

    session::SessionModel model_;
    std::optional<Id> dropTrack_;
    juce::Rectangle<int> view_;
    std::vector<Action> actions_;
    Popup popup_ = Popup::none;
    Id popupTrack_ = 0;
    int popupScene_ = -1;
    int midiBeats_ = 16;
    std::unique_ptr<ColourPicker> picker_;
    Id pickerClip_ = 0;
    std::unique_ptr<juce::FileChooser> chooser_;
};
}  // namespace daw::ui
