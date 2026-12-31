#pragma once

#include "core/InstrumentChoice.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw::ui {
// Peça da cadeia para a faixa MIDI sem instrumento, com VST, ou com um VST abrindo (ou que não abriu).
class InstrumentCard : public juce::Component {
public:
    enum class Mode { empty, vst, load };
    static constexpr int kHeight = 228;

    InstrumentCard(Mode mode, TrackInstrument current, InstrumentLoad load, double now);
    int preferredWidth() const { return mode_ == Mode::load ? 300 : mode_ == Mode::empty ? 262 : 243; }

    std::function<void(juce::Point<int>)> onSwap;  // ponto (desta peça) onde o menu abre
    std::function<void(const InstrumentChoice&)> onPick;
    std::function<void()> onOpenWindow;
    std::function<void()> onCancel;
    std::function<void()> onRetry;

    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    juce::String title() const;
    juce::Rectangle<float> swapArea() const;
    juce::Rectangle<float> openArea() const;
    juce::Rectangle<float> menuArea() const;  // "..." da peça de VST
    juce::Rectangle<float> quickArea(int index) const;  // 0 Sampler SFZ, 1 Drum rack, 2 "Escolher instrumento"
    juce::Rectangle<float> loadButton(int index) const;  // 0 Cancelar ou Escolher outro, 1 Tentar de novo
    void paintKeyboard(juce::Graphics& g) const;
    void paintLoad(juce::Graphics& g) const;
    void paintEmpty(juce::Graphics& g) const;

    Mode mode_;
    TrackInstrument current_;
    InstrumentLoad load_;
    double now_;
};
}  // namespace daw::ui
