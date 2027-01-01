#pragma once

#include "ui/instrument/InstrumentView.h"

#include <array>
#include <memory>

namespace daw::ui {
// Sampler SFZ: arquivo e estado da carga, envelope, teclado e os botões do envelope, afinação e volume.
class SamplerView : public InstrumentView {
public:
    static constexpr int kCardWidth = 468;

    SamplerView(Backend& backend, Id id, bool window);

private:
    void paintBody(juce::Graphics& g) override;
    void layoutBody() override;
    void refreshBody() override;
    bool bodyMouseDown(const juce::MouseEvent& e) override;
    void bodyMouseUp() override;
    bool acceptsFile(const juce::File& file) const override;
    void dropFile(const juce::File& file, juce::Point<int> at) override;
    juce::String footerText() const override;
    juce::String footerSide() const override;

    juce::File file() const;
    juce::Rectangle<float> fileBox() const;
    juce::Rectangle<float> envelopeArea() const;
    juce::Rectangle<float> keyboardBox() const;
    juce::Rectangle<float> keysArea() const;
    juce::Rectangle<float> loadButton() const;  // Carregar, Cancelar ou Procurar
    juce::Rectangle<float> removeButton() const;
    juce::Rectangle<float> stepButton(bool next) const;    // instrumento anterior e próximo
    juce::Rectangle<float> octaveButton(bool next) const;  // janela
    bool canStep() const;
    int firstNote() const { return window_ ? 12 * (octave_ + 1) : 48; }
    int lastNote() const { return firstNote() + (window_ ? 48 : 35); }
    juce::Rectangle<float> keyBounds(int note) const;
    int keyUnder(juce::Point<float> p) const;
    void paintFile(juce::Graphics& g) const;
    void paintEnvelope(juce::Graphics& g) const;
    void paintKeyboard(juce::Graphics& g) const;
    void chooseFile();
    void load(const juce::File& file);
    void step(int delta);

    int octave_ = 3;   // primeira oitava da janela (C3 a C7)
    int pressed_ = -1;
    std::vector<std::unique_ptr<FxKnob>> knobs_;  // na ordem de info_.values ("fine" só na janela)
    std::unique_ptr<juce::FileChooser> chooser_;
};
}  // namespace daw::ui
