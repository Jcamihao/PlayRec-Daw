#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw::ui {
// Visor de número (classe .visor): fundo preto, texto laranja. Texto secundário opcional.
class LcdField : public juce::Component {
public:
    LcdField();

    void setMain(const juce::String& text, const juce::Font& font);
    void setSecondary(const juce::String& text, const juce::Font& font, bool visible);
    void setColours(juce::Colour text, juce::Colour border);
    void setDimmed(bool dimmed) { dimmed_ = dimmed; repaint(); }
    int preferredWidth() const;

    void paint(juce::Graphics& g) override;

private:
    juce::String main_, secondary_;
    juce::Font mainFont_, secondaryFont_;
    bool secondaryVisible_ = false;
    bool dimmed_ = false;
    juce::Colour textColour_, borderColour_;
};
}  // namespace daw::ui
