#include "ui/clip/ClipEditor.h"

#include "core/MidiTools.h"
#include "core/Seek.h"
#include "engine/Backend.h"
#include "ui/footer/FooterModel.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TimelineView.h"

#include <algorithm>
#include <cmath>

namespace daw::ui {
using draw::drawText;

namespace {
constexpr float kClipW = 196.0f;
constexpr float kSideW = 178.0f;
constexpr float kGap = 5.0f;
constexpr float kHeader = 24.0f;
constexpr float kRow = 21.0f;
constexpr float kLabel = 16.0f;  // rótulo de 14 px e 2 de folga
constexpr float kToolbar = 30.0f;
constexpr float kRuler = 32.0f;
constexpr float kLane = 52.0f;
constexpr float kStatus = 28.0f;
constexpr float kKeys = 52.0f;

const double kGrids[] = {1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0, 4.0};
const char* const kGridNames[] = {"1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T", "1 compasso"};
const char* const kNotes[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
const char* const kScales[] = {"Maior", "Menor", "Menor harm\xc3\xb4nica", "Dorian", "Mixolydian", "Penta maior", "Penta menor"};

juce::String utf(const char* text) { return juce::String::fromUTF8(text); }
juce::String pitchName(int pitch) { return juce::String{kNotes[pitch % 12]} + juce::String(pitch / 12 - 1); }
juce::String decimal(double value, int places) { return juce::String(value, places).replace(".", ","); }
juce::String position(double beats) { return juce::String{footer::positionText(beats)}; }
juce::String length(double beats) { return juce::String{footer::lengthText(beats)}; }
bool isBlack(int pitch)
{
    const int step = pitch % 12;
    return step == 1 || step == 3 || step == 6 || step == 8 || step == 10;
}
}  // namespace

ClipEditor::ClipEditor(Backend& backend, TimelineView& timeline) : backend_(backend), timeline_(timeline)
{
    setWantsKeyboardFocus(true);
}

void ClipEditor::report(const daw::Status& status)
{
    if (!status.ok() && onStatus) {
        onStatus(status);
    }
}

void ClipEditor::changed()
{
    refresh();
    if (onChanged) {
        onChanged();
    }
}

void ClipEditor::open(Id clip)
{
    target_ = clip;
    seenSelection_ = timeline_.selectedClip();
    refresh();
}

double ClipEditor::gridBeats() const { return kGrids[gridIndex_]; }
juce::String ClipEditor::gridName() const { return kGridNames[gridIndex_]; }

void ClipEditor::refresh()
{
    // o clipe escolhido na timeline vale; sem escolha, fica o último mostrado
    const auto selection = timeline_.selectedClip();
    if (selection != seenSelection_) {
        seenSelection_ = selection;
        if (selection) {
            target_ = selection;
        }
    }
    const auto before = clip_ ? std::optional<Id>{clip_->id} : std::nullopt;
    clip_.reset();
    notes_.clear();
    cursor_ = -1.0;
    if (const auto clips = backend_.clips().list(); clips.ok() && target_) {
        for (const auto& info : clips.value()) {
            if (info.id == *target_) {
                clip_ = info;
            }
        }
    }
    if (!clip_) {
        repaint();
        return;
    }
    if (const auto detail = backend_.clips().detail(clip_->id); detail.ok()) {
        detail_ = detail.value();
    }
    if (detail_.midi) {
        if (const auto notes = backend_.notes().list(clip_->id); notes.ok()) {
            notes_ = notes.value();
        }
    }
    // cor: a própria do clipe ou a da faixa
    int number = 0;
    if (const auto tracks = backend_.tracks().list(); tracks.ok()) {
        int counted = 0;
        for (const auto& track : tracks.value()) {
            counted += track.kind != TrackKind::group ? 1 : 0;
            if (track.id == clip_->track) {
                number = counted;
                tint_ = track.colour ? tintOfHex(track.colour->hex()) : tintOfToken("faixa", (std::max(1, number) - 1) % 8 + 1);
            }
        }
    }
    if (clip_->colour) {
        tint_ = tintOfHex(clip_->colour->hex());
    }
    if (before != std::optional<Id>{clip_->id}) {  // outro clipe: vista e seleção começam de novo
        scroll_ = 0.0;
        zoom_ = 1.0;
        selected_.clear();
        rampFrom_.reset();
        rampTo_.reset();
        if (!notes_.empty()) {
            int low = 127;
            int high = 0;
            for (const auto& note : notes_) {
                low = std::min(low, note.pitch.value());
                high = std::max(high, note.pitch.value());
            }
            topPitch_ = (low + high) / 2 + 7;
        }
    }
    if (const auto tempo = backend_.transport().tempo(); tempo.ok()) {
        bpm_ = tempo.value().value();
    }
    const auto state = backend_.transport().state();
    const bool rolling = state.ok() && state.value() != TransportState::stopped;
    if (rolling && !rolling_) {
        followHeld_ = false;
    }
    rolling_ = rolling;
    if (const auto beats = backend_.transport().beats(); beats.ok() && !clip_->scene) {
        const double at = beats.value().value - clip_->start.value;
        cursor_ = at >= 0.0 && at <= clip_->length.value ? at : -1.0;
    }
    if (rolling_ && !followHeld_ && timeline_.follow() && cursor_ >= 0.0 && zoom_ > 1.0) {
        if (const auto next = followScroll(cursor_, scroll_, clip_->length.value / zoom_)) {
            scroll_ = std::min(*next, clip_->length.value - clip_->length.value / zoom_);
        }
    }
    std::erase_if(selected_, [this](Id id) {
        return std::none_of(notes_.begin(), notes_.end(), [id](const Note& note) { return note.id == id; });
    });
    repaint();
}

roll::View ClipEditor::view() const
{
    roll::View out;
    out.width = grid_.getWidth();
    out.height = grid_.getHeight();
    out.scroll = scroll_;
    out.visible = clip_ ? clip_->length.value / zoom_ : 4.0;
    if (detail_.midi) {
        out.rows = roll::rowsFor(notes_, fold_, topPitch_, std::max(6, static_cast<int>(grid_.getHeight() / 15.0f)));
    }
    return out;
}

// ---------------------------------------------------------------- pintura

void ClipEditor::panel(juce::Graphics& g, juce::Rectangle<float>& box, const juce::String& title, juce::Colour bg, juce::Colour ink)
{
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 2.0f);
    const auto header = box.removeFromTop(kHeader);
    g.setColour(bg);
    g.fillRect(header);
    drawText(g, title, header.reduced(9.0f, 0.0f), fonts::text(12.0f, 700), ink, juce::Justification::centredLeft);
    box.reduce(8.0f, 7.0f);
}

void ClipEditor::field(juce::Graphics& g, juce::Rectangle<float> box, const char* label, const juce::String& value, Act act)
{
    drawText(g, utf(label), box.removeFromTop(14.0f), fonts::text(11.0f), token("texto-apoio"), juce::Justification::centredLeft);
    box.removeFromTop(2.0f);
    g.setColour(token("visor"));
    g.fillRoundedRectangle(box, 1.0f);
    drawText(g, value, box.reduced(4.0f, 0.0f), fonts::number(16.0f, 500), token("visor-texto"), juce::Justification::centred);
    if (act != Act::none) {
        zones_.push_back({box, act});
    }
}

void ClipEditor::choice(juce::Graphics& g, juce::Rectangle<float> box, const char* label, const juce::String& value, Act act)
{
    drawText(g, utf(label), box.removeFromTop(14.0f), fonts::text(11.0f), token("texto-apoio"), juce::Justification::centredLeft);
    box.removeFromTop(2.0f);
    g.setColour(token("controle"));
    g.fillRoundedRectangle(box, 1.0f);
    auto inner = box.reduced(6.0f, 0.0f);
    const auto arrow = inner.removeFromRight(10.0f);
    drawText(g, value, inner, fonts::text(12.0f, 600), token("texto"), juce::Justification::centredLeft);
    juce::Path chevron;
    chevron.startNewSubPath(arrow.getX() + 2.0f, arrow.getCentreY() - 1.5f);
    chevron.lineTo(arrow.getCentreX(), arrow.getCentreY() + 1.5f);
    chevron.lineTo(arrow.getRight() - 2.0f, arrow.getCentreY() - 1.5f);
    g.setColour(token("texto-apoio"));
    g.strokePath(chevron, juce::PathStrokeType{1.6f});
    if (act != Act::none) {
        zones_.push_back({box, act});
    }
}

void ClipEditor::button(juce::Graphics& g, juce::Rectangle<float> box, const char* label, Act act, bool on, bool enabled)
{
    g.setColour(token(on ? "ligado" : "controle"));
    g.fillRoundedRectangle(box, 1.0f);
    drawText(g, utf(label), box.reduced(3.0f, 0.0f), fonts::text(12.0f, 600),
             token(on ? "ligado-texto" : enabled ? "texto" : "texto-desabilitado"), juce::Justification::centred);
    if (enabled && act != Act::none) {
        zones_.push_back({box, act});
    }
}

namespace {
juce::Rectangle<float> take(juce::Rectangle<float>& box, float height)
{
    const auto row = box.removeFromTop(height);
    box.removeFromTop(7.0f);
    return row;
}
std::pair<juce::Rectangle<float>, juce::Rectangle<float>> halves(juce::Rectangle<float> row, float second = 0.0f)
{
    const auto right = row.removeFromRight(second > 0.0f ? second : (row.getWidth() - kGap) / 2.0f);
    row.removeFromRight(kGap);
    return {row, right};
}
}  // namespace

void ClipEditor::paintClipPanel(juce::Graphics& g, juce::Rectangle<float> box)
{
    const auto header = box.withHeight(kHeader);
    panel(g, box, utf(clip_->name.c_str()), tint_.bg, tint_.ink);
    zones_.push_back({header, Act::header});
    const bool slot = clip_->scene.has_value();
    const double start = drag_ == Act::start && fieldPreview_ ? *fieldPreview_ : clip_->start.value;
    const double end = drag_ == Act::end && fieldPreview_ ? *fieldPreview_ : clip_->start.value + clip_->length.value;
    const double size = drag_ == Act::size && fieldPreview_ ? *fieldPreview_ : clip_->length.value;
    const bool small = box.getHeight() < 270.0f;  // janela baixa: linhas mais juntas
    const auto row = [&box, small](float height) {
        const auto out = box.removeFromTop(height);
        box.removeFromTop(small ? 3.0f : 7.0f);
        return out;
    };
    auto pair = halves(row(kLabel + kRow));
    field(g, pair.first, "In\xc3\xad" "cio", slot ? juce::String{"-"} : position(start), slot ? Act::none : Act::start);
    field(g, pair.second, "Fim", slot ? juce::String{"-"} : position(end), slot ? Act::none : Act::end);
    button(g, row(kRow), "Duplicar clipe", Act::duplicate, false, !slot);
    button(g, row(kRow), "Repetir o clipe", Act::loop, detail_.looped);
    pair = halves(row(kLabel + kRow));
    field(g, pair.first, "Come\xc3\xa7o da volta", "1.1.1", Act::none);
    field(g, pair.second, "Tamanho", length(size), slot ? Act::none : Act::size);
    pair = halves(row(kLabel + kRow), box.getWidth() - 62.0f - kGap);
    field(g, pair.first, "Compasso", "4/4", Act::none);
    choice(g, pair.second, "Balan\xc3\xa7o", "Reto", Act::none);
    pair = halves(row(kLabel + kRow), box.getWidth() - 62.0f - kGap);
    choice(g, pair.first, "Tom", kNotes[root_], Act::key);
    choice(g, pair.second, "Escala", utf(kScales[static_cast<int>(scaleType_)]), Act::scale);
}

void ClipEditor::paintNotesPanel(juce::Graphics& g, juce::Rectangle<float> box)
{
    panel(g, box, "Todas as notas", token("controle"), token("texto"));
    int low = 127;
    int high = 1;
    for (const auto& note : notes_) {
        low = std::min(low, note.velocity.value());
        high = std::max(high, note.velocity.value());
    }
    if (notes_.empty()) {
        low = high = 100;
    }
    const auto shown = [this](Act act, double now) { return drag_ == act && fieldPreview_ ? *fieldPreview_ : now; };
    const bool small = box.getHeight() < 270.0f;
    const auto row = [&box, small](float height) {
        const auto out = box.removeFromTop(height);
        box.removeFromTop(small ? 3.0f : 7.0f);
        return out;
    };
    auto pair = halves(row(kLabel + kRow));
    field(g, pair.first, "Transpor", juce::String(juce::roundToInt(shown(Act::transpose, 0.0))) + " st", Act::transpose);
    field(g, pair.second, "Oitava", juce::String(juce::roundToInt(shown(Act::octave, 0.0))), Act::octave);
    pair = halves(row(kRow));
    button(g, pair.first, "Metade", Act::half);
    button(g, pair.second, "Dobro", Act::twice);
    pair = halves(row(kRow));
    button(g, pair.first, "Ligar notas", Act::legato);
    button(g, pair.second, "Inverter", Act::reverse);
    pair = halves(row(kLabel + kRow));
    field(g, pair.first, "Velocity de", juce::String(juce::roundToInt(shown(Act::velLow, low))), Act::velLow);
    field(g, pair.second, "at\xc3\xa9", juce::String(juce::roundToInt(shown(Act::velHigh, high))), Act::velHigh);
    pair = halves(row(kLabel + kRow), 58.0f);
    choice(g, pair.first, "Encaixar em", gridName(), Act::snapTo);
    field(g, pair.second, "For\xc3\xa7" "a", juce::String(juce::roundToInt(shown(Act::strength, strength_ * 100.0))) + "%",
          Act::strength);
    button(g, row(kRow), "Encaixar notas", Act::snapNotes);
}

void ClipEditor::paintAudioPanel(juce::Graphics& g, juce::Rectangle<float> box)
{
    panel(g, box, utf("\xc3\x81udio"), token("controle"), token("texto"));
    const auto shown = [this](Act act, double now) { return drag_ == act && fieldPreview_ ? *fieldPreview_ : now; };
    const bool small = box.getHeight() < 270.0f;
    const auto row = [&box, small](float height) {
        const auto out = box.removeFromTop(height);
        box.removeFromTop(small ? 3.0f : 7.0f);
        return out;
    };
    // clipe da Session sempre segue; Modo e BPM original ainda são só aparência
    const bool inSlot = clip_->scene.has_value();
    button(g, row(kRow), "Seguir o andamento", Act::follow, inSlot || detail_.followsTempo, !inSlot);
    auto pair = halves(row(kLabel + kRow), 74.0f);
    choice(g, pair.first, "Modo", "Ritmo", Act::none);
    field(g, pair.second, "BPM original", "--", Act::none);
    pair = halves(row(kLabel + kRow));
    field(g, pair.first, "Ganho", decimal(shown(Act::gain, detail_.gainDb), 1) + " dB", Act::gain);
    field(g, pair.second, "Transpor", "0 st", Act::none);
    pair = halves(row(kLabel + kRow));
    field(g, pair.first, "Fade entrada", juce::String(juce::roundToInt(shown(Act::fadeIn, detail_.fadeIn) * 1000.0)) + " ms",
          Act::fadeIn);
    field(g, pair.second, "Fade sa\xc3\xad" "da",
          juce::String(juce::roundToInt(shown(Act::fadeOut, detail_.fadeOut) * 1000.0)) + " ms", Act::fadeOut);
    button(g, row(kRow), "Tocar ao contr\xc3\xa1rio", Act::none);
    button(g, row(kRow), "Mostrar o arquivo", Act::showFile, false, !detail_.file.empty());
}

void ClipEditor::paintToolbar(juce::Graphics& g, juce::Rectangle<float> box)
{
    g.setColour(token("superficie-2"));
    g.fillRect(box);
    auto row = box.reduced(6.0f, 0.0f).withSizeKeepingCentre(box.getWidth() - 12.0f, kRow);
    // Grade à direita
    const auto font = fonts::text(12.0f, 600);
    const float gridW = font.getStringWidthFloat(gridName()) + 30.0f;
    auto grid = row.removeFromRight(gridW);
    g.setColour(token("controle"));
    g.fillRoundedRectangle(grid, 1.0f);
    drawText(g, gridName(), grid.withTrimmedRight(14.0f), font, token("texto"), juce::Justification::centred);
    juce::Path chevron;
    chevron.startNewSubPath(grid.getRight() - 14.0f, grid.getCentreY() - 1.5f);
    chevron.lineTo(grid.getRight() - 11.0f, grid.getCentreY() + 1.5f);
    chevron.lineTo(grid.getRight() - 8.0f, grid.getCentreY() - 1.5f);
    g.setColour(token("texto-apoio"));
    g.strokePath(chevron, juce::PathStrokeType{1.6f});
    zones_.push_back({grid, Act::grid});
    row.removeFromRight(6.0f);
    drawText(g, "Grade", row.removeFromRight(36.0f), fonts::text(12.0f), token("texto-apoio"), juce::Justification::centredLeft);

    // abas no meio: Envelopes ainda sem motor
    const float tabsW = 168.0f;
    const juce::Rectangle<float> tabs{box.getCentreX() - tabsW / 2.0f, box.getCentreY() - 13.0f, tabsW, 26.0f};
    float left = row.getX();
    if (detail_.midi) {
        const auto tool = [&](juce::Rectangle<float> area, bool on, Act act, const char* path) {
            g.setColour(token(on ? "ligado" : "controle"));
            g.fillRoundedRectangle(area, 1.0f);
            draw::drawSvg(g, area.withSizeKeepingCentre(14.0f, 14.0f), 14.0f, 14.0f,
                          draw::kStroke + draw::strokeWidth(1.5f), std::string{"<path d=\""} + path + "\"/>",
                          token(on ? "ligado-texto" : "texto-apoio"));
            zones_.push_back({area, act});
        };
        tool({left, row.getY(), 24.0f, kRow}, !pencil_, Act::select, "M3 1.500v10l2.700-2.400 1.700 3.600 1.600-.8-1.700-3.500h3.600z");
        tool({left + 26.0f, row.getY(), 24.0f, kRow}, pencil_, Act::pencil, "M2 12l.7-3L9.500 2.200l2.300 2.300L5 11.300z");
        left += 55.0f;
        const auto toggle = [&](const char* label, bool on, Act act) {
            const float w = font.getStringWidthFloat(utf(label)) + 16.0f;
            if (left + w < tabs.getX() - 4.0f) {
                button(g, {left, row.getY(), w, kRow}, label, act, on);
                left += w + kGap;
            }
        };
        toggle("S\xc3\xb3 as usadas", fold_, Act::fold);
        toggle("Destacar escala", highlight_, Act::highlight);
    } else {
        const juce::File file{utf(detail_.file.c_str())};
        drawText(g, file.getFileName(), {left, row.getY(), std::max(0.0f, tabs.getX() - left - 6.0f), kRow}, fonts::text(12.0f),
                 token("texto-apoio"), juce::Justification::centredLeft);
    }
    g.setColour(token("campo"));
    g.fillRoundedRectangle(tabs, 2.0f);
    auto inner = tabs.reduced(2.0f);
    const auto first = inner.removeFromLeft(72.0f);
    inner.removeFromLeft(2.0f);
    g.setColour(token("controle-ativo"));
    g.fillRoundedRectangle(first, 1.0f);
    drawText(g, detail_.midi ? "Notas" : "Onda", first, font, token("texto"), juce::Justification::centred);
    drawText(g, "Envelopes", inner, font, token("texto-apoio"), juce::Justification::centred);
}

void ClipEditor::paintRuler(juce::Graphics& g, juce::Rectangle<float> box)
{
    const auto at = view();
    g.saveState();
    g.reduceClipRegion(box.toNearestInt());
    const double pxPerBeat = at.visible > 0.0 ? box.getWidth() / at.visible : 0.0;
    double step = 2.0;  // design: de meio em meio compasso
    while (pxPerBeat > 0.0 && step * pxPerBeat < 34.0) {
        step *= 2.0;
    }
    const auto font = fonts::number(16.0f, 500);
    for (double beat = std::floor(scroll_ / step) * step; beat < scroll_ + at.visible; beat += step) {
        const float x = box.getX() + at.xOf(beat);
        const int bar = static_cast<int>(beat / 4.0) + 1;
        const bool half = std::fmod(beat, 4.0) > 0.5;
        g.setColour(token("grade-forte"));
        g.fillRect(x, box.getY() + 2.0f, 1.0f, 16.0f);
        drawText(g, juce::String(bar) + (half ? ".3" : ""), {x + 5.0f, box.getY() + 2.0f, 40.0f, 16.0f}, font,
                 token("texto-apoio"), juce::Justification::centredLeft);
    }
    const juce::Rectangle<float> loop{box.getX(), box.getBottom() - 11.0f, box.getWidth(), 8.0f};
    g.setColour(token(detail_.looped ? "destaque" : "controle-ativo"));
    g.fillRoundedRectangle(loop, 2.0f);
    g.setColour(token("texto"));
    g.fillRect(loop.withWidth(5.0f));
    g.fillRect(loop.withLeft(loop.getRight() - 5.0f));
    g.restoreState();
    zones_.push_back({box, Act::ruler});
}

void ClipEditor::paintRoll(juce::Graphics& g, juce::Rectangle<float> box)
{
    auto keys = box.removeFromLeft(kKeys);
    auto status = box.removeFromBottom(kStatus);
    status.setLeft(keys.getX());
    auto lane = box.removeFromBottom(kLane);
    auto laneScale = keys.removeFromBottom(kLane + kStatus).withTrimmedBottom(kStatus);
    grid_ = box;
    lane_ = lane;
    const auto at = view();
    const float rowH = at.rowHeight();

    g.setColour(token("campo"));
    g.fillRect(keys);
    g.setColour(token("fundo"));
    g.fillRect(box);
    for (std::size_t i = 0; i < at.rows.size(); ++i) {
        const int pitch = at.rows[i];
        const float y = box.getY() + rowH * static_cast<float>(i);
        const auto key = juce::Rectangle<float>{keys.getX(), y, keys.getWidth(), rowH - 1.0f};
        g.setColour(token(isBlack(pitch) ? "tecla-preta" : "tecla-branca"));
        g.fillRect(key);
        if (rowH >= 9.0f && (fold_ || rowH >= 13.0f || pitch % 12 == 0)) {
            drawText(g, pitchName(pitch), key.withTrimmedLeft(7.0f), fonts::text(11.0f, 600),
                     token(isBlack(pitch) ? "tecla-preta-texto" : "tecla-texto"), juce::Justification::centredLeft);
        }
        if (highlight_ && inScale(pitch, root_, scaleType_)) {
            g.setColour(token("superficie"));
            g.fillRect(box.getX(), y, box.getWidth(), rowH - 1.0f);
        }
        g.setColour(token("grade"));
        g.fillRect(box.getX(), y + rowH - 1.0f, box.getWidth(), 1.0f);
    }

    g.saveState();
    g.reduceClipRegion(box.getSmallestIntegerContainer().getUnion(lane.getSmallestIntegerContainer()));
    const double pxPerBeat = at.visible > 0.0 ? box.getWidth() / at.visible : 0.0;
    double step = gridBeats();
    while (pxPerBeat > 0.0 && step * pxPerBeat < 7.0) {
        step *= 2.0;
    }
    for (double k = std::floor(scroll_ / step); k * step < scroll_ + at.visible; k += 1.0) {
        const double beat = k * step;
        const bool bar = std::abs(beat / 4.0 - std::round(beat / 4.0)) < 1e-6;
        g.setColour(token(bar ? "controle-ativo" : "grade"));
        g.fillRect(box.getX() + at.xOf(beat), box.getY(), 1.0f, box.getHeight());
    }

    const auto& notes = shownNotes();
    const auto paintNote = [&](const Note& note) {
        const int row = at.rowOfPitch(note.pitch.value());
        const float x = box.getX() + at.xOf(note.start.value);
        const float w = std::max(3.0f, static_cast<float>(note.length.value * pxPerBeat) - 1.0f);
        const bool chosen = selected_.count(note.id) > 0;
        if (row >= 0) {
            const juce::Rectangle<float> area{x, box.getY() + rowH * static_cast<float>(row), w, std::max(3.0f, rowH - 1.0f)};
            g.saveState();
            g.reduceClipRegion(box.toNearestInt());
            g.setColour(tint_.bg);
            g.fillRoundedRectangle(area, 2.0f);
            g.setColour(chosen ? token("selecao") : tint_.fio);
            g.drawRoundedRectangle(area.reduced(chosen ? 1.0f : 0.5f), 2.0f, chosen ? 2.0f : 1.0f);
            if (w > 30.0f && rowH >= 12.0f) {
                drawText(g, pitchName(note.pitch.value()), area.reduced(3.0f, 0.0f), fonts::text(11.0f, 700), tint_.ink,
                         juce::Justification::centredLeft);
            }
            g.restoreState();
        }
        const float top = lane.getBottom() - lane.getHeight() * (0.06f + note.velocity.value() / 127.0f * 0.78f);
        g.setColour(chosen ? token("selecao") : tint_.bg);
        g.fillRect(x, top, w, 2.0f);
        g.fillEllipse(x - 3.0f, top - 3.0f, 8.0f, 8.0f);
    };
    g.setColour(token("fundo"));
    g.fillRect(lane);
    for (const auto& note : notes) {
        paintNote(note);
    }
    if (drawing_) {
        paintNote(*drawing_);
    }
    if (band_) {
        g.setColour(token("selecao"));
        g.drawRect(*band_, 1.0f);
    }
    if (cursor_ >= scroll_) {
        g.setColour(token("cursor"));
        g.fillRect(box.getX() + at.xOf(cursor_) - 1.0f, box.getY(), 2.0f, box.getHeight());
    }
    g.restoreState();
    g.setColour(token("borda"));
    g.fillRect(lane.getX() - kKeys, lane.getY(), lane.getWidth() + kKeys, 1.0f);
    auto marks = laneScale.reduced(6.0f, 4.0f);
    const auto small = fonts::number(13.0f, 500);
    drawText(g, "127", marks.removeFromTop(12.0f), small, token("texto-apoio"), juce::Justification::centredRight);
    drawText(g, "1", marks.removeFromBottom(12.0f), small, token("texto-apoio"), juce::Justification::centredRight);
    drawText(g, "64", marks, small, token("texto-apoio"), juce::Justification::centredRight);
    zones_.push_back({box, Act::roll});
    zones_.push_back({lane, Act::lane});

    g.setColour(token("superficie-2"));
    g.fillRect(status);
    auto row = status.reduced(8.0f, 4.0f);
    const auto number = [&](const juce::String& value, Act act) {
        const auto area = row.removeFromRight(38.0f);
        g.setColour(token("visor"));
        g.fillRoundedRectangle(area, 1.0f);
        drawText(g, value, area, fonts::number(16.0f, 500), token("visor-texto"), juce::Justification::centred);
        zones_.push_back({area, act});
        row.removeFromRight(5.0f);
    };
    const auto label = [&](const char* text, float width) {
        drawText(g, utf(text), row.removeFromRight(width), fonts::text(12.0f), token("texto-apoio"),
                 juce::Justification::centredRight);
        row.removeFromRight(5.0f);
    };
    const auto shown = [this](Act act, double now) {
        return juce::String(juce::roundToInt(drag_ == act && fieldPreview_ ? *fieldPreview_ : now));
    };
    number(shown(Act::rampTo, rampTo_.value_or(100)), Act::rampTo);
    label("a", 8.0f);
    number(shown(Act::rampFrom, rampFrom_.value_or(100)), Act::rampFrom);
    label("Subida", 44.0f);
    number(utf("\xc2\xb1") + shown(Act::varyBy, varyBy_), Act::varyBy);
    label("at\xc3\xa9", 20.0f);
    button(g, row.removeFromRight(52.0f), "Variar", Act::vary);
    row.removeFromRight(8.0f);
    drawText(g, "Velocity", row.removeFromRight(52.0f), fonts::text(12.0f, 600), token("texto"), juce::Justification::centredLeft);
    juce::String text;
    for (const auto& note : notes) {
        if (selected_.count(note.id) > 0) {
            text = selected_.size() > 1 ? juce::String(static_cast<int>(selected_.size())) + " notas marcadas"
                                        : "Nota " + pitchName(note.pitch.value()) + ", velocity " + juce::String(note.velocity.value());
            break;
        }
    }
    if (notes.empty()) {
        text = "Duplo clique cria uma nota";
    }
    drawText(g, text, row, fonts::text(12.0f), token("texto-apoio"), juce::Justification::centredLeft);
}

void ClipEditor::paintWave(juce::Graphics& g, juce::Rectangle<float> box)
{
    auto status = box.removeFromBottom(kStatus);
    grid_ = box;
    lane_ = {};
    const auto at = view();
    g.setColour(token("fundo"));
    g.fillRect(box);
    g.saveState();
    g.reduceClipRegion(box.toNearestInt());
    const double pxPerBeat = at.visible > 0.0 ? box.getWidth() / at.visible : 0.0;
    double step = gridBeats();
    while (pxPerBeat > 0.0 && step * pxPerBeat < 9.0) {
        step *= 2.0;
    }
    for (double k = std::floor(scroll_ / step); k * step < scroll_ + at.visible; k += 1.0) {
        const double beat = k * step;
        g.setColour(token(std::abs(beat / 4.0 - std::round(beat / 4.0)) < 1e-6 ? "controle-ativo" : "grade"));
        g.fillRect(box.getX() + at.xOf(beat), box.getY(), 1.0f, box.getHeight());
    }
    const double total = std::max(1e-9, clip_->length.value);
    const int columns = static_cast<int>(box.getWidth());
    const float middle = box.getCentreY();
    const float half = box.getHeight() / 2.0f - 8.0f;
    const double gain = drag_ == Act::gain && fieldPreview_ ? *fieldPreview_ : detail_.gainDb;
    const float scale = static_cast<float>(std::pow(10.0, gain / 20.0));
    if (columns > 0) {
        if (const auto peaks = backend_.waveforms().peaks(clip_->id, scroll_ / total, (scroll_ + at.visible) / total, columns)) {
            g.setColour(tint_.bg);
            for (int i = 0; i < columns && i < static_cast<int>(peaks->size()); ++i) {
                const auto& peak = (*peaks)[static_cast<std::size_t>(i)];
                const float top = middle - std::clamp(peak.max * scale, 0.0f, 1.0f) * half;
                const float bottom = middle - std::clamp(peak.min * scale, -1.0f, 0.0f) * half;
                g.fillRect(box.getX() + static_cast<float>(i), top, 1.0f, std::max(1.0f, bottom - top));
            }
        }
    }
    g.setColour(token("fundo"));
    g.fillRect(box.getX(), middle, box.getWidth(), 1.0f);
    // fades: linha do canto de baixo até a alça
    const double seconds = std::max(1e-9, secondsAt(total, bpm_));
    const auto fade = [&](Act handle, Act number, double now, bool in) {
        const double value = drag_ == number && fieldPreview_ ? *fieldPreview_ : now;
        const double beats = std::min(1.0, value / seconds) * total;
        const float x = std::clamp(box.getX() + at.xOf(in ? beats : total - beats), box.getX() + 6.0f, box.getRight() - 6.0f);
        const float corner = box.getX() + at.xOf(in ? 0.0 : total);
        const float y = box.getY() + box.getHeight() * 0.06f + 3.0f;
        g.setColour(token("texto"));
        g.drawLine(corner, box.getBottom() - 8.0f, x, y, 2.0f);
        const juce::Rectangle<float> square{x - 5.5f, y - 5.5f, 11.0f, 11.0f};
        g.fillRect(square);
        g.setColour(token("fundo"));
        g.drawRect(square, 2.0f);
        zones_.push_back({square.expanded(4.0f), handle});
    };
    zones_.push_back({box, Act::roll});
    fade(Act::fadeInHandle, Act::fadeIn, detail_.fadeIn, true);
    fade(Act::fadeOutHandle, Act::fadeOut, detail_.fadeOut, false);
    if (cursor_ >= scroll_) {
        g.setColour(token("cursor"));
        g.fillRect(box.getX() + at.xOf(cursor_) - 1.0f, box.getY(), 2.0f, box.getHeight());
    }
    g.restoreState();

    g.setColour(token("superficie-2"));
    g.fillRect(status);
    const auto text = status.reduced(8.0f, 0.0f);
    drawText(g, utf("O arquivo original n\xc3\xa3o muda."), text, fonts::text(12.0f), token("texto-apoio"),
             juce::Justification::centredLeft);
    if (detail_.sampleRate > 0) {
        const auto channels = detail_.channels == 1 ? utf("mono") : detail_.channels == 2 ? utf("est\xc3\xa9reo")
                                                                                        : juce::String(detail_.channels) + " canais";
        drawText(g, decimal(detail_.sampleRate / 1000.0, detail_.sampleRate % 1000 == 0 ? 0 : 1) + " kHz, " +
                        juce::String(detail_.bits) + " bits, " + channels,
                 text, fonts::text(12.0f), token("texto-apoio"), juce::Justification::centredRight);
    }
}

void ClipEditor::paint(juce::Graphics& g)
{
    zones_.clear();
    g.fillAll(token("superficie"));
    auto box = getLocalBounds().toFloat().reduced(8.0f, 6.0f);
    if (!clip_) {
        const float dashes[] = {4.0f, 3.0f};
        g.setColour(token("controle-ativo"));
        juce::Path frame;
        frame.addRoundedRectangle(box.reduced(0.5f), 2.0f);
        juce::Path dashed;
        juce::PathStrokeType{1.0f}.createDashedStroke(dashed, frame, dashes, 2);
        g.fillPath(dashed);
        drawText(g, "Clique num clipe da Timeline ou da Session para editar aqui.", box, fonts::text(13.0f), token("texto-apoio"),
                 juce::Justification::centred);
        return;
    }
    paintClipPanel(g, box.removeFromLeft(kClipW));
    box.removeFromLeft(kGap);
    if (detail_.midi) {
        paintNotesPanel(g, box.removeFromLeft(kSideW));
    } else {
        paintAudioPanel(g, box.removeFromLeft(kSideW));
    }
    box.removeFromLeft(kGap);
    paintToolbar(g, box.removeFromTop(kToolbar));
    auto ruler = box.removeFromTop(kRuler);
    if (detail_.midi) {
        ruler.removeFromLeft(kKeys);
        paintRoll(g, box);
    } else {
        paintWave(g, box);
    }
    paintRuler(g, ruler);  // depois da grade: usa a largura dela
}

// ---------------------------------------------------------------- gestos

ClipEditor::Zone ClipEditor::zoneAt(juce::Point<float> at) const
{
    for (auto it = zones_.rbegin(); it != zones_.rend(); ++it) {
        if (it->area.contains(at)) {
            return *it;
        }
    }
    return {{}, Act::none};
}

double ClipEditor::fieldValue(Act act) const
{
    int low = 127;
    int high = 1;
    for (const auto& note : notes_) {
        low = std::min(low, note.velocity.value());
        high = std::max(high, note.velocity.value());
    }
    switch (act) {
        case Act::start: return clip_->start.value;
        case Act::end: return clip_->start.value + clip_->length.value;
        case Act::size: return clip_->length.value;
        case Act::velLow: return notes_.empty() ? 100 : low;
        case Act::velHigh: return notes_.empty() ? 100 : high;
        case Act::strength: return strength_ * 100.0;
        case Act::varyBy: return varyBy_;
        case Act::rampFrom: return rampFrom_.value_or(100);
        case Act::rampTo: return rampTo_.value_or(100);
        case Act::gain: return detail_.gainDb;
        case Act::fadeIn: return detail_.fadeIn;
        case Act::fadeOut: return detail_.fadeOut;
        default: return 0.0;
    }
}

double ClipEditor::nudged(Act act, double value, int steps, bool fine) const
{
    const double grid = fine ? 0.0625 : 1.0;
    switch (act) {
        case Act::start: return std::clamp(value + steps * grid, 0.0, clip_->start.value + clip_->length.value - grid);
        case Act::end: return std::max(clip_->start.value + grid, value + steps * grid);
        case Act::size: return std::max(grid, value + steps * grid);
        case Act::transpose: return std::clamp(value + steps, -48.0, 48.0);
        case Act::octave: return std::clamp(value + steps / 3, -4.0, 4.0);
        case Act::velLow:
        case Act::velHigh:
        case Act::rampFrom:
        case Act::rampTo: return std::clamp(value + steps, 1.0, 127.0);
        case Act::strength: return std::clamp(value + steps * (fine ? 1.0 : 5.0), 0.0, 100.0);
        case Act::varyBy: return std::clamp(value + steps, 0.0, 64.0);
        case Act::gain: return std::clamp(value + steps * (fine ? 0.1 : 0.5), -60.0, 24.0);
        case Act::fadeIn:
        case Act::fadeOut:
            return std::clamp(value + steps * (fine ? 0.001 : 0.01), 0.0, secondsAt(clip_->length.value, bpm_));
        default: return value;
    }
}

template <class Change> void ClipEditor::transform(Change change)
{
    if (!clip_ || notes_.empty()) {
        return;
    }
    report(backend_.notes().transform(clip_->id, change));
    changed();
}

void ClipEditor::applyNotes(const std::vector<Note>& edited)
{
    transform([&edited](std::vector<Note> notes) -> Result<std::vector<Note>> {
        for (auto& note : notes) {
            for (const auto& next : edited) {
                if (next.id == note.id) {
                    note = next;
                }
            }
        }
        return notes;
    });
}

void ClipEditor::commitField(Act act, double value)
{
    const Id id = clip_->id;
    const double start = clip_->start.value;
    const double end = start + clip_->length.value;
    const int whole = juce::roundToInt(value);
    int low = juce::roundToInt(fieldValue(Act::velLow));
    int high = juce::roundToInt(fieldValue(Act::velHigh));
    switch (act) {
        case Act::start: report(backend_.clips().trim(id, Beats{value}, Beats{end - value})); break;
        case Act::end: report(backend_.clips().trim(id, clip_->start, Beats{value - start})); break;
        case Act::size: report(backend_.clips().trim(id, clip_->start, Beats{value})); break;
        case Act::transpose:
            if (whole != 0 && !notes_.empty()) {
                report(backend_.notes().transpose(id, whole));
            }
            break;
        case Act::octave:
            if (whole != 0 && !notes_.empty()) {
                report(backend_.notes().transpose(id, whole * 12));
            }
            break;
        case Act::velLow:
            transform([whole, high](std::vector<Note> notes) { return velocityRange(std::move(notes), whole, std::max(whole, high)); });
            return;
        case Act::velHigh:
            transform([whole, low](std::vector<Note> notes) { return velocityRange(std::move(notes), std::min(whole, low), whole); });
            return;
        case Act::strength: strength_ = value / 100.0; break;
        case Act::varyBy: varyBy_ = whole; break;
        case Act::rampFrom:
        case Act::rampTo: {
            (act == Act::rampFrom ? rampFrom_ : rampTo_) = whole;
            const int from = rampFrom_.value_or(100);
            const int to = rampTo_.value_or(100);
            transform([from, to](std::vector<Note> notes) { return velocityRamp(std::move(notes), from, to); });
            return;
        }
        case Act::gain: report(backend_.clips().setAudio(id, value, detail_.fadeIn, detail_.fadeOut)); break;
        case Act::fadeIn: report(backend_.clips().setAudio(id, detail_.gainDb, value, detail_.fadeOut)); break;
        case Act::fadeOut: report(backend_.clips().setAudio(id, detail_.gainDb, detail_.fadeIn, value)); break;
        default: return;
    }
    changed();
}

void ClipEditor::menuFor(Act act, juce::Rectangle<float> area)
{
    juce::PopupMenu menu;
    if (act == Act::key) {
        for (int i = 0; i < 12; ++i) {
            menu.addItem(i + 1, kNotes[i], true, i == root_);
        }
    } else if (act == Act::scale) {
        for (int i = 0; i < 7; ++i) {
            menu.addItem(i + 1, utf(kScales[i]), true, i == static_cast<int>(scaleType_));
        }
    } else {
        for (int i = 0; i < 7; ++i) {
            menu.addItem(i + 1, kGridNames[i], true, i == gridIndex_);
        }
    }
    const auto screen = localAreaToGlobal(area.toNearestInt());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen),
                       [safe = juce::Component::SafePointer<ClipEditor>{this}, act](int chosen) {
                           if (safe == nullptr || chosen <= 0) {
                               return;
                           }
                           if (act == Act::key) {
                               safe->root_ = chosen - 1;
                           } else if (act == Act::scale) {
                               safe->scaleType_ = static_cast<ScaleType>(chosen - 1);
                           } else {
                               safe->gridIndex_ = chosen - 1;
                           }
                           safe->repaint();
                       });
}

void ClipEditor::press(Act act, juce::Rectangle<float> area)
{
    const Id id = clip_->id;
    const double size = clip_->length.value;
    switch (act) {
        case Act::duplicate:
            timeline_.selectClip(id);
            timeline_.duplicateSelection();
            changed();
            break;
        case Act::loop:
            report(backend_.clips().setLooped(id, !detail_.looped));
            changed();
            break;
        case Act::follow:
            report(backend_.clips().setFollowsTempo(id, !detail_.followsTempo));
            changed();
            break;
        case Act::key:
        case Act::scale:
        case Act::snapTo:
        case Act::grid: menuFor(act, area); break;
        case Act::half: transform([](std::vector<Note> notes) { return stretch(std::move(notes), 0.5); }); break;
        case Act::twice: transform([](std::vector<Note> notes) { return stretch(std::move(notes), 2.0); }); break;
        case Act::legato: transform([size](std::vector<Note> notes) { return legato(std::move(notes), Beats{size}); }); break;
        case Act::reverse: transform([](std::vector<Note> notes) { return daw::reverse(std::move(notes)); }); break;
        case Act::snapNotes:
            if (!notes_.empty()) {
                report(backend_.notes().quantise(id, Beats{gridBeats()}, strength_));
                changed();
            }
            break;
        case Act::vary:
            if (!notes_.empty()) {
                report(backend_.notes().humanise(id, Beats{0.0}, varyBy_, static_cast<std::uint64_t>(juce::Time::currentTimeMillis())));
                changed();
            }
            break;
        case Act::showFile: juce::File{utf(detail_.file.c_str())}.revealToUser(); break;
        case Act::select: pencil_ = false; break;
        case Act::pencil: pencil_ = true; break;
        case Act::fold: fold_ = !fold_; break;
        case Act::highlight: highlight_ = !highlight_; break;
        case Act::header:
            timeline_.openOverlay(TimelineView::Overlay::colourClip, id);
            break;
        default: break;
    }
    repaint();
}

void ClipEditor::seekAt(float x, const juce::ModifierKeys& mods)
{
    if (!clip_ || clip_->scene) {
        return;
    }
    const auto at = view();
    const double beat = std::clamp(at.beatAt(x - grid_.getX()), 0.0, clip_->length.value);
    const double snapped = snapToGrid(beat, gridBeats(), mods.isAltDown() || mods.isShiftDown());
    report(backend_.transport().seek(Seconds{secondsAt(clip_->start.value + snapped, bpm_)}));
    cursor_ = snapped;
    repaint();
}

void ClipEditor::mouseDown(const juce::MouseEvent& e)
{
    active_ = true;
    grabKeyboardFocus();
    drag_ = Act::none;
    fieldPreview_.reset();
    preview_.reset();
    drawing_.reset();
    band_.reset();
    if (!clip_) {
        return;
    }
    const auto zone = zoneAt(e.position);
    dragZone_ = zone;
    dragStart_ = e.position;
    switch (zone.act) {
        case Act::start:
        case Act::end:
        case Act::size:
        case Act::transpose:
        case Act::octave:
        case Act::velLow:
        case Act::velHigh:
        case Act::strength:
        case Act::varyBy:
        case Act::rampFrom:
        case Act::rampTo:
        case Act::gain:
        case Act::fadeIn:
        case Act::fadeOut:
            drag_ = zone.act;
            dragValue_ = fieldValue(zone.act);
            break;
        case Act::fadeInHandle:
        case Act::fadeOutHandle:
            drag_ = zone.act == Act::fadeInHandle ? Act::fadeIn : Act::fadeOut;
            dragZone_.act = zone.act;
            dragValue_ = fieldValue(drag_);
            break;
        case Act::ruler:
            drag_ = Act::ruler;
            seekAt(e.position.x, e.mods);
            break;
        case Act::roll: {
            if (!detail_.midi) {
                drag_ = Act::ruler;
                seekAt(e.position.x, e.mods);
                break;
            }
            const auto at = view();
            const float x = e.position.x - grid_.getX();
            const float y = e.position.y - grid_.getY();
            const auto hit = roll::hitNote(at, notes_, x, y);
            if (hit.index >= 0) {
                const Id note = notes_[static_cast<std::size_t>(hit.index)].id;
                if (e.mods.isPopupMenu()) {  // botão direito apaga
                    report(backend_.notes().remove(clip_->id, note));
                    changed();
                    break;
                }
                if (e.mods.isCtrlDown() || e.mods.isShiftDown()) {
                    if (!selected_.erase(note)) {
                        selected_.insert(note);
                    }
                } else if (selected_.count(note) == 0) {
                    selected_ = {note};
                }
                drag_ = Act::roll;
                dragNote_ = hit.index;
                dragEdge_ = hit.edge;
            } else if (pencil_ && !e.mods.isPopupMenu()) {
                drawing_ = roll::noteAt(at.beatAt(x), at.pitchAt(y), gridBeats(), e.mods.isAltDown(), clip_->length.value);
                selected_.clear();
                drag_ = Act::pencil;
            } else {
                if (!e.mods.isCtrlDown() && !e.mods.isShiftDown()) {
                    selected_.clear();
                }
                drag_ = Act::select;  // laço de seleção
            }
            repaint();
            break;
        }
        case Act::lane:
            drag_ = Act::lane;
            mouseDrag(e);
            break;
        default: press(zone.act, zone.area); break;
    }
}

void ClipEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (!clip_ || drag_ == Act::none) {
        return;
    }
    const bool free = e.mods.isAltDown();
    const auto at = view();
    if (dragZone_.act == Act::fadeInHandle || dragZone_.act == Act::fadeOutHandle) {
        const double beat = std::clamp(at.beatAt(e.position.x - grid_.getX()), 0.0, clip_->length.value);
        const double beats = dragZone_.act == Act::fadeInHandle ? beat : clip_->length.value - beat;
        fieldPreview_ = secondsAt(beats, bpm_);
    } else if (drag_ == Act::ruler) {
        seekAt(e.position.x, e.mods);
    } else if (drag_ == Act::roll) {
        if (!preview_ && e.getDistanceFromDragStart() < 3) {
            return;  // o tremido do clique não move a nota
        }
        const auto& grabbed = notes_[static_cast<std::size_t>(dragNote_)];
        const double deltaBeats = at.beatAt(e.position.x - grid_.getX()) - at.beatAt(dragStart_.x - grid_.getX());
        const int deltaPitch = at.pitchAt(e.position.y - grid_.getY()) - at.pitchAt(dragStart_.y - grid_.getY());
        auto next = notes_;
        for (auto& note : next) {
            if (selected_.count(note.id) == 0 && note.id != grabbed.id) {
                continue;
            }
            note = dragEdge_ ? roll::resized(note, note.start.value + note.length.value + deltaBeats, gridBeats(), free)
                             : roll::moved(note, deltaBeats, deltaPitch, gridBeats(), free, clip_->length.value);
        }
        preview_ = std::move(next);
    } else if (drag_ == Act::pencil && drawing_) {
        *drawing_ = roll::resized(*drawing_, at.beatAt(e.position.x - grid_.getX()) + gridBeats() / 2.0, gridBeats(), free);
    } else if (drag_ == Act::select) {
        band_ = juce::Rectangle<float>{dragStart_, e.position}.getIntersection(grid_);
        selected_.clear();
        for (const auto& note : notes_) {
            const int row = at.rowOfPitch(note.pitch.value());
            const float left = grid_.getX() + at.xOf(note.start.value);
            const juce::Rectangle<float> area{left, grid_.getY() + at.rowHeight() * static_cast<float>(row),
                                              grid_.getX() + at.xOf(note.start.value + note.length.value) - left, at.rowHeight()};
            if (row >= 0 && area.intersects(*band_)) {
                selected_.insert(note.id);
            }
        }
    } else if (drag_ == Act::lane) {
        // velocidade: a haste mais perto do ponteiro; se estiver marcada, todas as marcadas
        const auto& source = preview_ ? *preview_ : notes_;
        if (!preview_) {
            float best = 9.0f;
            dragNote_ = -1;
            for (std::size_t i = 0; i < notes_.size(); ++i) {
                const float distance = std::abs(grid_.getX() + at.xOf(notes_[i].start.value) - e.position.x);
                if (distance < best) {
                    best = distance;
                    dragNote_ = static_cast<int>(i);
                }
            }
        }
        if (dragNote_ < 0) {
            return;
        }
        const float unit = ((lane_.getBottom() - e.position.y) / lane_.getHeight() - 0.06f) / 0.78f;
        const int velocity = std::clamp(juce::roundToInt(unit * 127.0f), 1, 127);
        const Id grabbed = notes_[static_cast<std::size_t>(dragNote_)].id;
        auto next = source;
        for (auto& note : next) {
            if (note.id == grabbed || (selected_.count(grabbed) > 0 && selected_.count(note.id) > 0)) {
                note.velocity = *Velocity::from(velocity);
            }
        }
        if (selected_.count(grabbed) == 0) {
            selected_ = {grabbed};
        }
        preview_ = std::move(next);
    } else {
        const int steps = -e.getDistanceFromDragStartY() / 4;
        fieldPreview_ = nudged(drag_, dragValue_, steps, e.mods.isShiftDown());
    }
    repaint();
}

void ClipEditor::mouseUp(const juce::MouseEvent&)
{
    const auto done = std::exchange(drag_, Act::none);
    dragZone_ = {};
    band_.reset();
    if (!clip_) {
        return;
    }
    if (fieldPreview_) {
        const double value = *std::exchange(fieldPreview_, std::nullopt);
        if (std::abs(value - fieldValue(done)) > 1e-9) {
            commitField(done, value);
        }
    } else if (preview_) {
        const auto edited = *std::exchange(preview_, std::nullopt);
        applyNotes(edited);
    } else if (done == Act::pencil && drawing_) {
        const auto added = backend_.notes().add(clip_->id, *drawing_);
        drawing_.reset();
        if (added.ok()) {
            selected_ = {added.value()};
        } else {
            report(added.error());
        }
        changed();
    }
    repaint();
}

void ClipEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (!clip_) {
        return;
    }
    const auto zone = zoneAt(e.position);
    if (zone.act == Act::header) {
        timeline_.closeOverlay();
        beginRename(zone.area);
    } else if (zone.act == Act::gain || zone.act == Act::fadeIn || zone.act == Act::fadeOut) {
        commitField(zone.act, 0.0);
    } else if (zone.act == Act::roll && detail_.midi && !pencil_) {
        const auto at = view();
        const float x = e.position.x - grid_.getX();
        const float y = e.position.y - grid_.getY();
        const auto hit = roll::hitNote(at, notes_, x, y);
        if (hit.index >= 0) {
            report(backend_.notes().remove(clip_->id, notes_[static_cast<std::size_t>(hit.index)].id));
        } else {
            const auto added = backend_.notes().add(
                clip_->id, roll::noteAt(at.beatAt(x), at.pitchAt(y), gridBeats(), e.mods.isAltDown(), clip_->length.value));
            if (added.ok()) {
                selected_ = {added.value()};
            } else {
                report(added.error());
            }
        }
        drag_ = Act::none;
        changed();
    }
}

void ClipEditor::mouseMove(const juce::MouseEvent& e)
{
    const auto zone = zoneAt(e.position);
    auto cursor = juce::MouseCursor::NormalCursor;
    if (zone.act == Act::roll && detail_.midi) {
        const auto hit = roll::hitNote(view(), notes_, e.position.x - grid_.getX(), e.position.y - grid_.getY());
        cursor = hit.edge ? juce::MouseCursor::LeftRightResizeCursor
                 : hit.index >= 0 ? juce::MouseCursor::DraggingHandCursor
                 : pencil_ ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor;
    } else if (zone.act == Act::ruler || (zone.act == Act::roll && !detail_.midi)) {
        cursor = juce::MouseCursor::PointingHandCursor;
    } else if (zone.act >= Act::start && zone.act <= Act::fadeOut) {
        cursor = juce::MouseCursor::PointingHandCursor;
    }
    setMouseCursor(cursor);
}

void ClipEditor::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (!clip_) {
        return;
    }
    const float along = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
    if (along == 0.0f) {
        return;
    }
    const bool up = (wheel.isReversed ? -along : along) > 0.0f;
    const double total = clip_->length.value;
    const double visible = total / zoom_;
    if (e.mods.isCtrlDown()) {
        const double under = view().beatAt(e.position.x - grid_.getX());
        const double share = visible > 0.0 ? std::clamp((under - scroll_) / visible, 0.0, 1.0) : 0.0;
        zoom_ = std::clamp(zoom_ * (up ? 1.25 : 0.8), 1.0, std::max(1.0, total));
        scroll_ = under - share * total / zoom_;
    } else if (e.mods.isShiftDown()) {
        // rola a partir de onde está: para baixo avança, para cima volta
        const double notches = std::clamp(std::abs(static_cast<double>(along)) / 0.234, 0.1, 4.0);
        scroll_ += (up ? -1.0 : 1.0) * visible * 0.125 * notches;
        followHeld_ = true;
    } else if (detail_.midi && !fold_) {
        topPitch_ = std::clamp(topPitch_ + (up ? 2 : -2), 0, 127);
    }
    scroll_ = std::clamp(scroll_, 0.0, std::max(0.0, total - total / zoom_));
    repaint();
}

bool ClipEditor::handleKey(const juce::KeyPress& key)
{
    if (!active_ || !isShowing() || !clip_ || !detail_.midi) {
        return false;
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        deleteSelected();
        return true;  // com o editor em uso, Del nunca apaga o clipe
    }
    if (key == juce::KeyPress::escapeKey && !selected_.empty()) {
        selected_.clear();
        repaint();
        return true;
    }
    if (key.getModifiers().isCtrlDown() && key.getKeyCode() == 'A') {
        for (const auto& note : notes_) {
            selected_.insert(note.id);
        }
        repaint();
        return true;
    }
    return false;
}

void ClipEditor::deleteSelected()
{
    if (selected_.empty()) {
        return;
    }
    report(backend_.notes().removeMany(clip_->id, {selected_.begin(), selected_.end()}));
    selected_.clear();
    changed();
}

void ClipEditor::selectNote(int index)
{
    if (index >= 0 && index < static_cast<int>(notes_.size())) {
        selected_ = {notes_[static_cast<std::size_t>(index)].id};
        repaint();
    }
}

void ClipEditor::beginRename(juce::Rectangle<float> area)
{
    rename_ = std::make_unique<juce::TextEditor>();
    rename_->setFont(fonts::text(12.0f, 700));
    rename_->setColour(juce::TextEditor::backgroundColourId, token("campo"));
    rename_->setColour(juce::TextEditor::textColourId, token("texto"));
    rename_->setColour(juce::TextEditor::outlineColourId, token("selecao"));
    rename_->setText(utf(clip_->name.c_str()), false);
    rename_->onReturnKey = [this] { finishRename(true); };
    rename_->onEscapeKey = [this] { finishRename(false); };
    rename_->onFocusLost = [this] { finishRename(true); };
    addAndMakeVisible(*rename_);
    rename_->setBounds(area.toNearestInt());
    rename_->grabKeyboardFocus();
    rename_->selectAll();
}

void ClipEditor::finishRename(bool commit)
{
    // O campo não pode ser destruído dentro do próprio aviso.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<ClipEditor>{this}, commit] {
        if (safe == nullptr || safe->rename_ == nullptr) {
            return;
        }
        const auto editor = std::move(safe->rename_);
        const auto text = editor->getText().trim();
        if (commit && safe->clip_ && text.isNotEmpty()) {
            safe->report(safe->backend_.clips().rename(safe->clip_->id, text.toStdString()));
            safe->changed();
        }
    });
}
}  // namespace daw::ui
