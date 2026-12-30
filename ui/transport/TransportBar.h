#pragma once

#include "ui/transport/CpuMeter.h"
#include "ui/transport/TransportModel.h"
#include "ui/widgets/KeyButton.h"
#include "ui/widgets/LcdField.h"
#include "ui/widgets/Segment.h"

#include <functional>

namespace daw::ui {
// Barra de transporte (64 px = 24 px do título + 40 px desta barra). Lê TransportView e manda ações.
class TransportBar : public juce::Component {
public:
    enum class Action { play, stop, record, undo, redo, metronome, countIn, loop, tap, exportWav, devices, timeline, session, navigator, bottomPanel, quantise };

    TransportBar();

    void update(const TransportView& view, bool timelineView);
    void setCompact(bool compact);
    void setNavigatorOpen(bool open) { navigatorOpen_ = open; }  // vale no próximo update
    void setPanelOpen(bool open) { panelOpen_ = open; }
    juce::Component& quantiseButton() { return quantBtn_; }  // âncora do menu
    void setMixerFull(bool full) { mixerFull_ = full; }  // nem Session nem Timeline acesos (mockup MixerTela)
    bool isCompact() const { return compact_; }

    std::function<void(Action)> onAction;
    std::function<void(double)> onTempo;  // BPM digitado no visor

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void wire(KeyButton& button, Action action);
    void relayout();

    bool compact_ = false;
    bool navigatorOpen_ = true;
    bool panelOpen_ = true;
    bool mixerFull_ = false;
    TransportView lastView_;
    bool lastTimeline_ = true;

    KeyButton navBtn_, bottomBtn_, sideBtn_, tapBtn_, metroBtn_, countBtn_, quantBtn_, followBtn_;
    KeyButton playBtn_, stopBtn_, recBtn_, loopBtn_, undoBtn_, redoBtn_, penBtn_, keyBtn_;
    KeyButton audioBtn_, exportBtn_, sessionBtn_, timelineBtn_;
    LcdField bpm_, form_, position_, loopStart_, loopLength_;
    CpuMeter cpu_;
    Segment navSeg_, tapSeg_, metroSeg_, followSeg_, transportSeg_, loopSeg_, undoSeg_, drawSeg_, audioSeg_, exportSeg_, viewSeg_;
};
}  // namespace daw::ui
