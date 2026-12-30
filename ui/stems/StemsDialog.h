#pragma once

#include "core/Id.h"
#include "core/StemJob.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw {
class Backend;
}

namespace daw::ui {
// Janelinha antes de separar: modelo, stems a manter, mutar a original e GPU. Não trava a tela.
class StemsDialog : public juce::Component {
public:
    StemsDialog(Backend& backend, Id clip);

    void paint(juce::Graphics& g) override;
    void resized() override;

    std::function<void()> onDone;  // fecha (separou ou cancelou)

private:
    void modelChanged();
    void separate();

    Backend& backend_;
    Id clip_;
    juce::Label title_;
    juce::ComboBox model_;
    juce::Label notice_;
    juce::OwnedArray<juce::ToggleButton> stems_;
    juce::ToggleButton mute_;
    juce::ToggleButton gpu_;
    juce::Label error_;
    juce::TextButton separate_;
    juce::TextButton cancel_;
};
}  // namespace daw::ui
