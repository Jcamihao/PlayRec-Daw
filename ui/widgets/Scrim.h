#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw::ui {
// Véu sobre a janela enquanto um diálogo está aberto (classe veu). Bloqueia cliques atrás dele.
class Scrim : public juce::Component {
public:
    Scrim() { setInterceptsMouseClicks(true, true); }
    void paint(juce::Graphics& g) override;
};
}  // namespace daw::ui
