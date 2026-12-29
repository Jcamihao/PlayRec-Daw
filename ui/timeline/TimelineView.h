#pragma once

#include "core/Id.h"
#include "core/TrackKind.h"
#include "ui/timeline/TimelineShapes.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// Timeline (tela de faixas): régua no topo e, abaixo, uma linha por faixa com cabeçalho e clipes.
// Medidas e cores do mockup Faixas.dc.html; tudo vem das portas do Backend. Sem backend = desabilitado.
class TimelineView : public juce::Component {
public:
    // Cor de faixa ou clipe: vem do token do tema (paleta padrão) ou da cor escolhida pelo usuário.
    struct Tint {
        juce::Colour bg;
        juce::Colour ink;
        juce::Colour fio;
    };

    struct ClipPaint {
        double startBars = 0.0;
        double lengthBars = 0.0;
        juce::String name;
        Tint tint;
        bool muted = false;
        ShapePath shape;
    };

    struct LevelPaint {
        double levelDb = -100.0;  // -100 = silêncio
        double peakDb = -100.0;
    };

    struct RowPaint {
        Id id = 0;
        TrackKind kind = TrackKind::audio;
        juce::String name;
        int number = 1;  // número da faixa (1 a 99)
        Tint tint;
        bool muted = false;
        bool solo = false;
        bool armed = false;
        bool hasInput = false;
        juce::String input;  // entrada da faixa; vazio = padrão
        double gainDb = 0.0;
        double pan = 0.0;  // -1 a 1
        LevelPaint level;
        std::vector<ClipPaint> clips;
    };

    explicit TimelineView(Backend& backend);
    ~TimelineView() override;

    void refresh();  // relê as portas e repinta
    void paint(juce::Graphics& g) override;
    void resized() override;

    // Usado pelo corpo (classe interna em TimelineView.cpp).
    Backend& backend() { return backend_; }
    const std::vector<RowPaint>& rows() const { return rows_; }
    float cursorBars() const { return cursorBars_; }
    bool loopOn() const { return loopOn_; }
    float loopFromBars() const { return loopFrom_; }
    float loopToBars() const { return loopTo_; }
    void addTrack();
    void mouseDown(const juce::MouseEvent& e) override;

    class Body;

private:
    Backend& backend_;
    std::vector<RowPaint> rows_;
    juce::Viewport viewport_;
    std::unique_ptr<Body> body_;
    float cursorBars_ = 0.0f;
    bool loopOn_ = false;
    float loopFrom_ = 0.0f;
    float loopTo_ = 0.0f;
    juce::Rectangle<float> addButton_;
};
}  // namespace daw::ui
