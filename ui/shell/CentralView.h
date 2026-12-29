#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw::ui {
// Área central (vazia por enquanto): mostra o nome da vista ativa.
class CentralView : public juce::Component {
public:
    void setView(const juce::String& viewName, bool projectOpen);
    void paint(juce::Graphics& g) override;

private:
    juce::String viewName_;
    bool projectOpen_ = false;
};
}  // namespace daw::ui
