#pragma once

#include "ui/mixer/MixerMaster.h"
#include "ui/mixer/MixerRows.h"
#include "ui/mixer/MixerStrips.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw::ui {
// Mixer inteiro: canais com rolagem horizontal à esquerda e o master fixo à direita.
// Tall = tela cheia do mockup (MixerTela): coluna do fader mais larga e escala ao lado do fader.
class MixerView : public juce::Component {
public:
    explicit MixerView(Backend& backend);
    ~MixerView() override;

    void setModel(const MixerModel& model);
    void setTall(bool tall);
    void setStatusHandler(std::function<void(const daw::Status&)> onStatus);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void layoutStrips();

    mixer::MixerStrips strips_;
    juce::Viewport viewport_;
    mixer::MixerMaster master_;
    bool tall_ = false;
    std::size_t channels_ = 0;
};
}  // namespace daw::ui
