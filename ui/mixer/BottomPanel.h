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
    static constexpr int kMixerHeight = 278;

    // timeline: dona do estado de grupo recolhido, que o mixer segue
    BottomPanel(Backend& backend, const TimelineView& timeline);

    void refresh(bool hasInput);
    void setOpen(bool open);
    bool isOpen() const { return open_; }
    void setTall(bool tall);
    int preferredHeight() const { return open_ ? kTabsHeight + kMixerHeight : kTabsHeight; }
    MixerView& mixer() { return mixer_; }

    std::function<void()> onToggle;
    std::function<void()> onDevices;
    std::function<void(const daw::Status&)> onStatus;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    Backend& backend_;
    const TimelineView& timeline_;
    MixerView mixer_;
    bool open_ = true;
    juce::String deviceName_;
    juce::Rectangle<float> deviceArea_;
    juce::Rectangle<float> arrowArea_;
};
}  // namespace daw::ui
