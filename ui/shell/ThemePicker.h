#pragma once

#include "ui/theme/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw::ui {
// Cartão de um tema (prévia, nome e descrição) na seção Aparência das Opções. Escolher vale na hora.
class ThemeCard : public juce::Component {
public:
    explicit ThemeCard(int themeIndex);
    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void setSelected(bool selected) { selected_ = selected; repaint(); }

private:
    int index_;
    bool selected_ = false;
};
}  // namespace daw::ui
