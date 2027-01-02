#pragma once

#include "ui/widgets/Tint.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
class TimelineView;

// Rodapé de 28 px (mockup Rodape.dc.html): o que está selecionado, a placa e os botões Clipe, Plugins,
// Mixer e tela cheia do mixer.
class FooterBar : public juce::Component {
public:
    static constexpr int kHeight = 28;

    struct Panel {
        bool open = true;
        bool plugins = false;
        bool full = false;
        bool session = false;
        bool clip = false;
    };

    FooterBar(Backend& backend, TimelineView& timeline);

    void refresh(const Panel& panel);
    void setDemoDevice(const juce::String& device) { demoDevice_ = device; }  // só para o snapshot

    // andamento da separação de stems ("Separando ensaio"); rótulo vazio = nada
    void setJob(const juce::String& label, int percent);

    std::function<void()> onJob;
    std::function<void()> onClip;
    std::function<void()> onPlugins;
    std::function<void()> onMixer;
    std::function<void()> onFull;
    std::function<void()> onDevices;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    struct Field {
        juce::String key;
        juce::String value;
    };
    struct Mini {
        bool instrument = false;
        bool missing = false;
    };
    struct ClipDrawing {
        std::vector<juce::Rectangle<float>> notes;  // em fração da caixa
        juce::Colour colour;
    };

    void readSelection();

    Backend& backend_;
    TimelineView& timeline_;
    Panel panel_;
    juce::String title_;
    std::vector<Field> fields_;
    juce::String device_;
    juce::String demoDevice_;
    juce::String trackNumber_;
    juce::String trackName_;
    std::optional<Tint> trackTint_;
    std::vector<Mini> minis_;
    ClipDrawing clip_;
    juce::String jobLabel_;
    int jobPercent_ = 0;
    juce::Rectangle<float> jobArea_, deviceArea_, clipArea_, pluginsArea_, mixerArea_, fullArea_;
};
}  // namespace daw::ui
