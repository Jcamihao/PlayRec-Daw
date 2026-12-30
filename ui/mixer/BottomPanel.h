#pragma once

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
    static constexpr int kMixerHeight = 140;  // mixer do painel inferior (mixer::kBodyH)

    // timeline: dona do estado de grupo recolhido e da seleção, que o mixer segue
    BottomPanel(Backend& backend, TimelineView& timeline);

    void refresh(bool hasInput);
    void setOpen(bool open);
    bool isOpen() const { return open_; }
    void setTabLit(bool lit) { tabLit_ = lit; repaint(); }
    void setTall(bool tall);
    int preferredHeight() const { return open_ ? kTabsHeight + kMixerHeight : kTabsHeight; }

    std::function<void()> onToggle;
    std::function<void()> onFull;     // aba Mixer: tela cheia e volta
    std::function<void()> onChanged;  // o mixer escreveu no projeto ou recolheu um grupo
    std::function<void(TrackKind)> onAddTrack;
    std::function<void()> onDevices;
    std::function<void(const daw::Status&)> onStatus;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    Backend& backend_;
    TimelineView& timeline_;
    MixerView mixer_;
    bool open_ = true;
    bool tabLit_ = true;
    bool hasInput_ = false;
    juce::Rectangle<float> mixerTab_;
    juce::String deviceName_;
    juce::Rectangle<float> deviceArea_;
    juce::Rectangle<float> arrowArea_;
};
}  // namespace daw::ui
