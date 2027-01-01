#pragma once

#include "ui/chain/ChainView.h"
#include "ui/clip/ClipEditor.h"
#include "ui/mixer/MixerView.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw {
class Backend;
}

namespace daw::ui {
class TimelineView;

// Painel inferior (mockup Main): o Mixer ou a cadeia de plugins. As abas são os botões do rodapé (ui/footer).
class BottomPanel : public juce::Component {
public:
    // alturas do mockup (painelh 395 ou 335 em janela baixa, menos o rodapé de 28)
    static constexpr int kHeight = 367;
    static constexpr int kLowHeight = 307;
    static constexpr int kLowWindow = 900;

    // timeline: dona do estado de grupo recolhido e da seleção, que o mixer segue
    BottomPanel(Backend& backend, TimelineView& timeline);

    void refresh(bool hasInput);
    void setOpen(bool open);
    bool isOpen() const { return open_; }
    void setTall(bool tall);
    void showPlugins(bool plugins);  // aba Plugins (cadeia de efeitos) no lugar do mixer
    void showClip();                 // aba Clipe (editor de clipe)
    bool showsClip() const { return clipTab_; }
    ClipEditor& clipEditor() { return clip_; }
    void setInstrumentController(InstrumentController* controller)
    {
        controller_ = controller;
        chain_.setInstrumentController(controller);
    }
    void refreshChain() { chain_.refresh(); }
    void updateLevels(const std::vector<LevelInfo>& levels, Id master)
    {
        if (mixer_.isShowing()) {
            mixer_.setLevels(levels, master);
        }
    }
    // Arrasto de timbre sobre o mixer (canal de faixa) e a cadeia (menu e salvar do timbre).
    std::optional<Id> trackAt(juce::Point<int> at) const;  // coordenadas deste painel
    void setDropTrack(std::optional<Id> track) { mixer_.setDropTrack(track); }
    ChainView& chain() { return chain_; }
    bool showsPlugins() const { return plugins_; }
    static constexpr int kChainHeight = 241;  // aba Plugins (mockup: plugh 269 menos o rodapé)
    int preferredHeight(int windowHeight) const
    {
        const int mixer = windowHeight < kLowWindow ? kLowHeight : kHeight;
        return open_ ? (plugins_ ? kChainHeight : mixer) : 0;
    }
    void setMixerDemo(std::function<void(MixerModel&)> demo) { demo_ = std::move(demo); }  // só para o snapshot

    std::function<void()> onChanged;  // o mixer escreveu no projeto ou recolheu um grupo
    std::function<void(TrackKind)> onAddTrack;
    std::function<void(const daw::Status&)> onStatus;

    std::function<void(Id effect)> onOpenEffect;
    std::function<void(Id track, juce::Component& source, juce::Point<int> at)> onInstrumentMenu;
    // menu de inserir e lista de efeitos de um canal; area em coordenadas de source
    std::function<void(Id track, juce::Component& source, juce::Rectangle<int> area)> onAddEffect;
    std::function<void(Id track, juce::Component& source, juce::Rectangle<int> area)> onShowEffects;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void fillInstruments(MixerModel& model) const;  // primeiro espaço das faixas MIDI
    InstrumentController* controller_ = nullptr;
    Backend& backend_;
    TimelineView& timeline_;
    MixerView mixer_;
    ChainView chain_;
    ClipEditor clip_;
    bool clipTab_ = false;
    bool plugins_ = false;
    bool open_ = true;
    bool hasInput_ = false;
    std::function<void(MixerModel&)> demo_;
};
}  // namespace daw::ui