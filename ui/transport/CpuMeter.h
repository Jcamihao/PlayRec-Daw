#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw::ui {
// "CPU 12% v" e, na janela larga, a barra segmentada ao lado (mockup Transporte).
class CpuMeter : public juce::Component {
public:
    void setLoad(double load);  // 0 a 1
    void setWide(bool wide) { wide_ = wide; repaint(); }  // rótulo "CPU" e barra (classe .larga)
    int preferredWidth() const;
    void paint(juce::Graphics& g) override;

private:
    int boxWidth() const;

    int percent_ = 0;
    bool wide_ = true;
};
}  // namespace daw::ui
