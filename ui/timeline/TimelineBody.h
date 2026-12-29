#pragma once

#include "core/Id.h"
#include "ui/timeline/TimelineView.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace daw::ui {
// Corpo da timeline (dentro da viewport): grade, linhas de faixa e de grupo, clipes e cursor.
// Desenha e roteia o clique para as ações da TimelineView.
class TimelineBody : public juce::Component {
public:
    explicit TimelineBody(TimelineView& view);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

private:
    enum class Act {
        mute, solo, arm, fader, pan, peak, trackChevron, groupChevron, name, input, menu, colour, rowBody, clip, emptyFaixa,
        emptyMidi, emptyImport
    };
    struct Hit {
        juce::Rectangle<float> area;
        Act act;
        Id row = 0;
        Id clip = 0;
    };

    float barX(double bars) const;
    void paintRow(juce::Graphics& g, const TimelineView::RowPaint& row, std::size_t index, float top, float height,
                  float width);
    void paintClip(juce::Graphics& g, const TimelineView::ClipPaint& clip, Id track, float top, float height,
                   float offsetBars, bool compact, const juce::Colour& trackFio);
    void paintEmpty(juce::Graphics& g, float width);
    const Hit* hitAt(juce::Point<float> at) const;

    TimelineView& view_;
    std::vector<Hit> hits_;
    juce::Rectangle<float> emptyFaixa_;
    juce::Rectangle<float> emptyMidi_;
    juce::Rectangle<float> emptyImport_;

    // arrastos em andamento
    bool dragging_ = false;
    Act dragAct_ = Act::fader;
    Id dragRow_ = 0;
    float dragStartX_ = 0.0f;
    float dragStartY_ = 0.0f;
    double dragStartValue_ = 0.0;
    Id dragClip_ = 0;
    Id dragClipTrack_ = 0;
    double dragClipStart_ = 0.0;
    double dragOffsetBars_ = 0.0;
    bool dragMoved_ = false;
};
}  // namespace daw::ui
