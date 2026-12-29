#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw::ui {
// Medidor de CPU (classe CPU). O motor ainda não informa o uso: mostra travessão, desabilitado.
class CpuMeter : public juce::Component {
public:
    int preferredWidth(bool compact) const;
    void setCompact(bool compact) { compact_ = compact; repaint(); }
    void paint(juce::Graphics& g) override;

private:
    bool compact_ = false;
};
}  // namespace daw::ui
