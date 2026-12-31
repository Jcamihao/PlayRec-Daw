#pragma once

#include "ui/mixer/MixerMaster.h"
#include "ui/mixer/MixerRows.h"
#include "core/TrackKind.h"
#include "ui/mixer/MixerStrips.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw::ui {
// Mixer inteiro: canais com rolagem horizontal à esquerda e o master fixo à direita.
// Tall = tela cheia do mockup (MixerTela), com os canais de Canais.dc.html.
class MixerView : public juce::Component {
public:
    explicit MixerView(Backend& backend);
    ~MixerView() override;

    void setModel(const MixerModel& model);
    void setLevels(const std::vector<LevelInfo>& levels, Id master);
    void setTall(bool tall);
    // chamado uma vez, pelo dono: erros, releitura após escrita, seta de grupo e botões do mixer vazio
    void setHandlers(std::function<void(const daw::Status&)> onStatus, std::function<void()> onChanged,
                     std::function<void(Id)> onToggleGroup, std::function<void(TrackKind)> onAddTrack);

    // efeitos dos canais: abrir a janela, menu de inserir e lista (o master não tem)
    void setEffectHandlers(std::function<void(Id)> onOpen,
                           std::function<void(Id, juce::Component&, juce::Rectangle<int>)> onAdd,
                           std::function<void(Id, juce::Component&, juce::Rectangle<int>)> onList);

    // primeiro espaço das faixas MIDI: menu de instrumento
    void setInstrumentHandler(std::function<void(Id, juce::Component&, juce::Rectangle<int>)> onInstrument)
    {
        strips_.onInstrument = std::move(onInstrument);
    }
    std::optional<Id> trackAt(juce::Point<int> at) const;  // coordenadas desta view
    void setDropTrack(std::optional<Id> track) { strips_.setDropTrack(track); }

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void layoutStrips();

    mixer::MixerStrips strips_;
    juce::Viewport viewport_;
    mixer::MixerMaster master_;
    bool tall_ = false;
    std::size_t channels_ = 0;
};
}  // namespace daw::ui
