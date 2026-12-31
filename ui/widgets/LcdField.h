#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace daw::ui {
// Visor de número (classe .visor). Texto secundário opcional; com onEdit, clicar permite digitar.
class LcdField : public juce::Component {
public:
    LcdField();

    void setMain(const juce::String& text, const juce::Font& font);
    // Os pontos do texto principal saem nesta fonte (a Doto desenha o ponto como uma cruz).
    void setDotFont(const juce::Font& font, float mainMinWidth);
    // Texto principal encostado à direita, com a margem pedida (visor de posição).
    void setRightAligned(float pad) { rightPad_ = pad; }
    void setSecondary(const juce::String& text, const juce::Font& font, bool visible);
    void setDimmed(bool dimmed) { dimmed_ = dimmed; repaint(); }
    int preferredWidth() const;

    std::function<void(const juce::String&)> onEdit;

    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    float mainWidth() const;
    void finishEdit(bool commit);

    juce::String main_, secondary_;
    juce::Font mainFont_{juce::FontOptions{}}, dotFont_{juce::FontOptions{}}, secondaryFont_{juce::FontOptions{}};
    std::unique_ptr<juce::TextEditor> editor_;
    float mainMinWidth_ = 0.0f;
    float rightPad_ = -1.0f;
    bool hasDotFont_ = false;
    bool secondaryVisible_ = false;
    bool dimmed_ = false;
};
}  // namespace daw::ui
