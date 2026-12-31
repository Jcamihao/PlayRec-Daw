#pragma once

#include "ui/chain/ChainView.h"
#include "ui/mixer/MixerView.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw {
class Backend;
}

namespace daw::ui {
class TimelineView;

// Painel inferior (mockup Abas + Mixer): abas, placa em uso e recolher. Piano roll e Plugins chegam na fase 6.
class BottomPanel : public juce::Component {
public:
    static constexpr int kTabsHeight = 38;
    static constexpr int kMixerHeight = 278;

    // timeline: dona do estado de grupo recolhido e da seleção, que o mixer segue
    BottomPanel(Backend& backend, TimelineView& timeline);

    void refresh(bool hasInput);
    void setOpen(bool open);
    bool isOpen() const { return open_; }
    void setTabLit(bool lit) { tabLit_ = lit; repaint(); }
    void setTall(bool tall);
    void showPlugins(bool plugins);  // aba Plugins (cadeia de efeitos) no lugar do mixer
    void setInstrumentController(InstrumentController* controller)
    {
        controller_ = controller;
        chain_.setInstrumentController(controller);
    }
    void refreshChain() { chain_.refresh(); }
    // Arrasto de timbre sobre o mixer (canal de faixa) e a cadeia (menu e salvar do timbre).
    std::optional<Id> trackAt(juce::Point<int> at) const;  // coordenadas deste painel
    void setDropTrack(std::optional<Id> track) { mixer_.setDropTrack(track); }
    ChainView& chain() { return chain_; }
    int preferredHeight() const { return open_ ? kTabsHeight + kMixerHeight : kTabsHeight; }

    std::function<void()> onToggle;
    std::function<void()> onFull;     // aba Mixer: tela cheia e volta
    std::function<void()> onChanged;  // o mixer escreveu no projeto ou recolheu um grupo
    std::function<void(TrackKind)> onAddTrack;
    std::function<void()> onDevices;
    std::function<void(const daw::Status&)> onStatus;

    std::function<void(Id effect)> onOpenEffect;
    std::function<void(Id track, juce::Component& source, juce::Point<int> at)> onInstrumentMenu;
    // menu de inserir e lista de efeitos de um canal; area em coordenadas de source
    std::function<void(Id track, juce::Component& source, juce::Rectangle<int> area)> onAddEffect;
    std::function<void(Id track, juce::Component& source, juce::Rectangle<int> area)> onShowEffects;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    void fillInstruments(MixerModel& model) const;  // primeiro espaço das faixas MIDI
    InstrumentController* controller_ = nullptr;
    Backend& backend_;
    TimelineView& timeline_;
    MixerView mixer_;
    ChainView chain_;
    bool plugins_ = false;
    bool tall_ = false;
    juce::Rectangle<float> pluginsTab_;
    bool open_ = true;
    bool tabLit_ = true;
    bool hasInput_ = false;
    juce::Rectangle<float> mixerTab_;
    juce::String deviceName_;
    juce::Rectangle<float> deviceArea_;
    juce::Rectangle<float> arrowArea_;
};
}  // namespace daw::ui