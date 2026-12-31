#pragma once

#include "ui/transport/CpuMeter.h"
#include "ui/transport/TransportModel.h"
#include "ui/widgets/KeyButton.h"
#include "ui/widgets/LcdField.h"

#include <functional>
#include <vector>

namespace daw::ui {
// Barra de transporte (mockup Transporte.dc.html): 32 px abaixo da barra de menus.
// Lê TransportView e manda ações. Controle sem motor fica desabilitado.
class TransportBar : public juce::Component {
public:
    enum class Action { play, stop, record, undo, redo, metronome, countIn, loop, tap, exportWav, devices, timeline, session, navigator, bottomPanel, quantise, rewind, follow };

    TransportBar();

    void update(const TransportView& view, bool timelineView);
    void setNavigatorOpen(bool open) { navigatorOpen_ = open; }  // vale no próximo update
    void setPanelOpen(bool open) { panelOpen_ = open; }
    juce::Component& quantiseButton() { return quantBtn_; }  // âncoras dos menus
    juce::Component& countInButton() { return countBtn_; }
    void setFollow(bool follow) { follow_ = follow; }  // vale no próximo update
    bool tempoEditing() const { return bpm_.editing(); }
    void commitTempo() { bpm_.commitEdit(); }
    bool isTempoField(const juce::Component* target) const { return target != nullptr && (target == &bpm_ || bpm_.isParentOf(target)); }
    void mouseDoubleClick(const juce::MouseEvent& e) override;  // duplo clique em Parar volta ao início
    void setMixerFull(bool full) { mixerFull_ = full; }  // nem Session nem Timeline acesos (mockup MixerTela)

    std::function<void(Action)> onAction;
    std::function<void(double)> onTempo;  // BPM digitado no visor
    std::function<void(int, bool, bool)> onTempoNudge;  // arrasto e roda no visor

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    // As duas luzes de MIDI (chegada e saída).
    class MidiLights : public juce::Component {
    public:
        void paint(juce::Graphics& g) override;
    };

    void wire(KeyButton& button, Action action);
    void relayout();

    bool navigatorOpen_ = true;
    bool panelOpen_ = true;
    bool mixerFull_ = false;
    bool follow_ = true;
    TransportView lastView_;
    bool lastTimeline_ = true;

    KeyButton navBtn_, bottomBtn_, sideBtn_, tapBtn_, nudgeBackBtn_, nudgeFwdBtn_, metroBtn_, countBtn_, quantBtn_;
    KeyButton scaleBtn_, keyNoteBtn_, scaleKindBtn_, followBtn_, playBtn_, stopBtn_, recBtn_;
    KeyButton overdubBtn_, autoRecBtn_, backToAutoBtn_, captureBtn_, sessionRecBtn_, punchInBtn_, loopBtn_, punchOutBtn_;
    KeyButton penBtn_, keyboardBtn_, keyMapBtn_, midiMapBtn_, audioBtn_, sessionBtn_, timelineBtn_;
    LcdField bpm_, form_, position_, loopStart_, loopLength_;
    MidiLights midiLights_;
    CpuMeter cpu_;
};
}  // namespace daw::ui
