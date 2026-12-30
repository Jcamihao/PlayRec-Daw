#pragma once

#include "ui/instrument/InstrumentView.h"

#include <array>
#include <memory>
#include <vector>

namespace daw::ui {
// Drum rack: 16 pads à esquerda, o pad escolhido à direita (sample, onda, volume, pan e tom).
class DrumView : public InstrumentView {
public:
    static constexpr int kCardWidth = 530;

    DrumView(Backend& backend, Id id, bool window);
    void select(int pad);

private:
    void paintBody(juce::Graphics& g) override;
    void layoutBody() override;
    void refreshBody() override;
    bool bodyMouseDown(const juce::MouseEvent& e) override;
    void bodyMouseUp() override;
    bool acceptsFile(const juce::File& file) const override;
    void dragOver(juce::Point<int> at) override;
    void dragEnd() override;
    void dropFile(const juce::File& file, juce::Point<int> at) override;
    juce::String footerText() const override;
    juce::String footerSide() const override;

    juce::Rectangle<float> padArea(int pad) const;
    int padUnder(juce::Point<float> p) const;  // -1 = nenhum
    juce::Rectangle<float> sampleBox() const;
    juce::Rectangle<float> waveArea() const;
    juce::Rectangle<float> muteButton() const;
    juce::Rectangle<float> swapButton() const;
    juce::Rectangle<float> emptyButton() const;
    void paintPad(juce::Graphics& g, int pad) const;
    void paintSample(juce::Graphics& g) const;
    void paintWave(juce::Graphics& g) const;
    void chooseFile();
    void setSample(int pad, const juce::File& file);
    const PadInfo& chosen() const { return info_.pads[static_cast<std::size_t>(selected_)]; }

    int selected_ = 0;
    int target_ = -1;    // pad sob o arquivo arrastado
    int pressed_ = -1;   // nota tocando pelo mouse
    std::array<std::unique_ptr<FxKnob>, 3> knobs_;  // volume, pan, tom
    std::vector<float> wave_;
    unsigned waveRevision_ = 0;
    int wavePad_ = -1;
    std::unique_ptr<juce::FileChooser> chooser_;
};
}  // namespace daw::ui
