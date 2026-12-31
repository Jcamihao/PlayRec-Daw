#pragma once

#include "core/Id.h"
#include "ui/timeline/AutomationLane.h"
#include "ui/timeline/TimelineView.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>
#include <vector>

namespace daw::ui {
// Corpo da timeline (dentro da viewport): grade, linhas de faixa e de grupo, clipes e cursor.
// Desenha e roteia o clique para as ações da TimelineView.
class TimelineBody : public juce::Component, public juce::TooltipClient {
public:
    explicit TimelineBody(TimelineView& view);

    void paint(juce::Graphics& g) override;
    juce::String getTooltip() override;  // timbre no botão pequeno e na faixa recolhida
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    void paintAutomation(juce::Graphics& g, const TimelineView::RowPaint& row, float top, float height, float width);
    void startAutoDrag(Id track, int index, juce::Point<float> at, bool created);
    int dragAutoIndex_ = -1;
    bool autoDragging_ = false;  // passou do tremido do clique
    bool pointCreated_ = false;  // o primeiro clique do duplo clique criou o ponto
    std::vector<std::vector<lane::Pixel>> lanes_;  // linhas desenhadas, para o clique valer só em cima
    enum class Act {
        icon, timbre, autoLane, autoPoint, autoTarget,
        mute, solo, arm, fader, gain, pan, peak, trackChevron, groupChevron, name, input, menu, colour, resize, clip, emptyFaixa,
        emptyMidi, emptyImport, monitorOff, monitorAuto, monitorOn, monitorCycle, loading
    };
    struct Hit {
        juce::Rectangle<float> area;
        Act act;
        Id row = 0;
        Id clip = 0;
        int index = -1;  // ponto (Act::autoPoint) ou linha em lanes_ (Act::autoLane)
    };

    struct Drop {
        bool valid = false;
        std::optional<Id> group;  // nullopt = fora de grupo
        float lineY = -1.0f;
    };

    float barX(double bars) const;
    void paintRow(juce::Graphics& g, const TimelineView::RowPaint& row, float top, float height, float width);
    void paintMark(juce::Graphics& g, double bars, float top, float height);
    void paintTrackHeader(juce::Graphics& g, const TimelineView::RowPaint& row, float top, float height, float shift);
    void paintWave(juce::Graphics& g, Id clip, juce::Rectangle<float> area);
    void paintClip(juce::Graphics& g, const TimelineView::ClipPaint& clip, Id track, float top, float height,
                   float offsetBars, bool compact);
    void paintEmpty(juce::Graphics& g, float width);
    void paintRowDrag(juce::Graphics& g, float width);
    Drop dropAt(float y) const;
    float faderLeft(const TimelineView::RowPaint& row) const;
    float faderWidth(const TimelineView::RowPaint& row) const;
    const Hit* hitAt(juce::Point<float> at, bool popup = false) const;
    const TimelineView::RowPaint* rowOf(Id id) const;

    TimelineView& view_;
    std::vector<Hit> hits_;
    juce::Rectangle<float> emptyFaixa_;
    juce::Rectangle<float> emptyMidi_;
    juce::Rectangle<float> emptyImport_;

    // arrastos em andamento
    bool dragging_ = false;
    bool rowDrag_ = false;  // cabeçalho sendo arrastado para dentro ou fora de um grupo
    Act dragAct_ = Act::fader;
    Id dragRow_ = 0;
    juce::Point<float> dragStart_;
    juce::Point<float> dragPos_;
    double dragStartValue_ = 0.0;
    Id dragClip_ = 0;
    Id dragClipTrack_ = 0;
    double dragClipStart_ = 0.0;
    double dragOffsetBars_ = 0.0;
    bool dragMoved_ = false;
};
}  // namespace daw::ui
