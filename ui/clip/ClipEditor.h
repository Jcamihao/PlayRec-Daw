#pragma once

#include "core/ClipDetail.h"
#include "core/ClipInfo.h"
#include "core/PianoRoll.h"
#include "core/Scale.h"
#include "core/Status.h"
#include "ui/widgets/Tint.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
class TimelineView;

// Editor de clipe (mockups Notas, ClipeAudio e PianoRoll): painéis do clipe à esquerda e, à direita,
// o piano roll (MIDI) ou a onda (áudio). Tudo vem das portas; a tela guarda só vista e seleção.
class ClipEditor : public juce::Component {
public:
    ClipEditor(Backend& backend, TimelineView& timeline);

    void refresh();                  // relê o clipe escolhido e repinta
    void open(Id clip);              // duplo clique, menu "Abrir no editor" e Session
    bool handleKey(const juce::KeyPress& key);  // Del, Esc e Ctrl+A das notas; só com o editor em uso
    void setActive(bool active) { active_ = active; }  // o último clique foi aqui?
    void selectNote(int index);      // só para o snapshot

    std::function<void(const daw::Status&)> onStatus;
    std::function<void()> onChanged;  // escreveu no projeto

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    enum class Act {
        none, header, start, end, size, duplicate, loop, key, scale,
        transpose, octave, half, twice, legato, reverse, velLow, velHigh, snapTo, strength, snapNotes,
        gain, fadeIn, fadeOut, showFile, follow,
        select, pencil, fold, highlight, grid, vary, varyBy, rampFrom, rampTo,
        ruler, roll, lane, fadeInHandle, fadeOutHandle
    };
    struct Zone {
        juce::Rectangle<float> area;
        Act act;
    };

    // pintura (ClipEditorPaint em ClipEditor.cpp)
    void paintClipPanel(juce::Graphics& g, juce::Rectangle<float> box);
    void paintNotesPanel(juce::Graphics& g, juce::Rectangle<float> box);
    void paintAudioPanel(juce::Graphics& g, juce::Rectangle<float> box);
    void paintToolbar(juce::Graphics& g, juce::Rectangle<float> box);
    void paintRuler(juce::Graphics& g, juce::Rectangle<float> box);
    void paintRoll(juce::Graphics& g, juce::Rectangle<float> box);
    void paintWave(juce::Graphics& g, juce::Rectangle<float> box);
    void panel(juce::Graphics& g, juce::Rectangle<float>& box, const juce::String& title, juce::Colour bg, juce::Colour ink);
    void field(juce::Graphics& g, juce::Rectangle<float> box, const char* label, const juce::String& value, Act act);
    void choice(juce::Graphics& g, juce::Rectangle<float> box, const char* label, const juce::String& value, Act act);
    void button(juce::Graphics& g, juce::Rectangle<float> box, const char* label, Act act, bool on = false, bool enabled = true);

    Zone zoneAt(juce::Point<float> at) const;
    double fieldValue(Act act) const;                    // valor de agora, na unidade do campo
    double nudged(Act act, double value, int steps, bool fine) const;
    void commitField(Act act, double value);
    void press(Act act, juce::Rectangle<float> area);    // botão de um clique
    void menuFor(Act act, juce::Rectangle<float> area);
    void report(const daw::Status& status);
    void changed();                                      // relê e avisa a casca
    void applyNotes(const std::vector<Note>& edited);    // um desfazer, casando pelo id
    template <class Change> void transform(Change change);
    void deleteSelected();
    void seekAt(float x, const juce::ModifierKeys& mods);
    void beginRename(juce::Rectangle<float> area);
    void finishRename(bool commit);
    double gridBeats() const;
    juce::String gridName() const;
    double bpm() const { return bpm_; }
    roll::View view() const;                             // geometria do piano roll (ou da onda)
    const std::vector<Note>& shownNotes() const { return preview_ ? *preview_ : notes_; }

    Backend& backend_;
    TimelineView& timeline_;
    std::optional<Id> target_;
    std::optional<Id> seenSelection_;
    std::optional<ClipInfo> clip_;
    ClipDetail detail_;
    std::vector<Note> notes_;
    Tint tint_;
    double bpm_ = 120.0;
    double cursor_ = -1.0;          // tempos desde o começo do clipe; < 0: fora
    bool rolling_ = false;
    bool followHeld_ = false;

    std::vector<Zone> zones_;
    juce::Rectangle<float> grid_;   // área das notas ou da onda
    juce::Rectangle<float> lane_;   // velocidades
    double scroll_ = 0.0;           // tempos
    double zoom_ = 1.0;             // 1 = clipe inteiro na largura
    int topPitch_ = 72;
    int gridIndex_ = 2;             // 1/16
    bool pencil_ = false;
    bool fold_ = false;
    bool highlight_ = true;
    int root_ = 0;
    ScaleType scaleType_ = ScaleType::minor;
    double strength_ = 1.0;
    int varyBy_ = 10;
    std::optional<int> rampFrom_, rampTo_;
    std::set<Id> selected_;
    bool active_ = false;

    Act drag_ = Act::none;
    Zone dragZone_{};
    juce::Point<float> dragStart_;
    double dragValue_ = 0.0;
    std::optional<double> fieldPreview_;
    std::optional<std::vector<Note>> preview_;
    int dragNote_ = -1;
    bool dragEdge_ = false;
    std::optional<Note> drawing_;
    std::optional<juce::Rectangle<float>> band_;
    std::unique_ptr<juce::TextEditor> rename_;
};
}  // namespace daw::ui
