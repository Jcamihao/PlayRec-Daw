#include "ui/timeline/TimelineView.h"

#include "core/Beats.h"
#include "core/ClipInfo.h"
#include "core/Colour.h"
#include "core/DeviceInfo.h"
#include "core/GainDb.h"
#include "core/LevelInfo.h"
#include "core/Pan.h"
#include "core/TrackInfo.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/stems/StemsDialog.h"
#include "ui/timeline/TimelineBody.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TimelinePopups.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <tuple>

namespace daw::ui {
using namespace draw;

namespace {
constexpr double kAlturaMs = 180.0;  // altura (altura de faixa e recolher)
constexpr double kGrupoMs = 200.0;   // grupo (faixas dentro do grupo)
constexpr double kCriarMs = 200.0;   // criar faixa
constexpr double kRemoverMs = 160.0; // remover faixa (curva de saída)


ShapeKind shapeKindFor(const juce::String& trackName, bool midi)
{
    const auto name = trackName.toLowerCase();
    if (name.contains("bateria") || name.contains("drum")) {
        return ShapeKind::drum;
    }
    if (name.contains("voz") || name.contains("coro") || name.contains("vocal")) {
        return ShapeKind::voice;
    }
    if (midi) {
        if (name.contains("baixo") || name.contains("bass")) {
            return ShapeKind::bass;
        }
        if (name.contains("teclado") || name.contains("piano") || name.contains("keys")) {
            return ShapeKind::keys;
        }
        return ShapeKind::pad;
    }
    return ShapeKind::tone;
}

// Formas do design: geradas uma vez, não a cada volta do relógio.
ShapePath cachedShape(ShapeKind kind, bool midi, double bars, int seed)
{
    static std::map<std::tuple<int, bool, double, int>, ShapePath> cache;
    const auto key = std::make_tuple(static_cast<int>(kind), midi, bars, seed);
    auto found = cache.find(key);
    if (found == cache.end()) {
        found = cache.emplace(key, midi ? midiShape(kind, bars) : waveShape(kind, bars, seed)).first;
    }
    return found->second;
}

double nowMs()
{
    return juce::Time::getMillisecondCounterHiRes();
}

juce::String hexName(const juce::Colour& colour)
{
    return juce::String{hexOf(colour)};
}
}  // namespace

bool TimelineView::animationsEnabled()
{
    return ThemeStore::instance().animationsEnabled();
}

void TimelineView::setAnimationsEnabled(bool enabled)
{
    ThemeStore::instance().setAnimationsEnabled(enabled);
}

// Divisória entre os cabeçalhos e os clipes: arrastar muda a largura; duplo clique volta ao padrão.
class TimelineView::HeaderEdge : public juce::Component {
public:
    explicit HeaderEdge(TimelineView& owner) : owner_(owner)
    {
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        startX_ = e.getScreenX();
        startW_ = owner_.headerW_;
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        owner_.setHeaderWidth(startW_ + static_cast<float>(e.getScreenX() - startX_), false);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        owner_.setHeaderWidth(owner_.headerPref_, true);
    }

    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        owner_.setHeaderWidth(draw::kHeaderDefaultW, true);
    }

private:
    TimelineView& owner_;
    int startX_ = 0;
    float startW_ = 0.0f;
};

TimelineView::TimelineView(Backend& backend) : backend_(backend), body_(std::make_unique<TimelineBody>(*this))
{
    viewport_.setViewedComponent(body_.get(), false);
    viewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport_);
    headerPref_ = std::clamp(static_cast<float>(ThemeStore::instance().layoutWidth("cabecalho-largura", draw::kHeaderDefaultW)), draw::kHeaderMinW,
                             draw::kHeaderMaxW);
    headerW_ = headerPref_;
    edge_ = std::make_unique<HeaderEdge>(*this);
    addAndMakeVisible(*edge_);  // por cima da viewport: é ela que recebe o arrasto
    stemsBar_ = std::make_unique<ui::StemsBar>(backend_);
    addAndMakeVisible(*stemsBar_);
}

TimelineView::~TimelineView()
{
    stopTimer();
    viewport_.setViewedComponent(nullptr, false);
}

void TimelineView::refresh()
{
    const auto tracks = backend_.tracks().list();
    const auto clips = backend_.clips().list();
    const auto levels = backend_.levels().levels();
    const bool noInput = backend_.devices().status().input.empty();
    std::vector<RowPaint> rows;
    std::map<Id, std::vector<ClipPaint>> clipsOf;

    if (tracks.ok()) {
        bool anyGroup = false;
        std::map<Id, Id> lastChildOf;
        std::map<Id, int> childCount;
        for (const auto& track : tracks.value()) {
            anyGroup = anyGroup || track.kind == TrackKind::group;
            if (track.group) {
                lastChildOf[*track.group] = track.id;
                ++childCount[*track.group];
            }
        }
        linha_ = anyGroup ? kLinhaGrupo : kLinha;

        int number = 0;
        for (const auto& track : tracks.value()) {
            RowPaint row;
            row.id = track.id;
            row.kind = track.kind;
            row.name = juce::String::fromUTF8(track.name.c_str());
            row.muted = track.mute;
            row.solo = track.solo;
            row.armed = track.armed;
            row.monitor = track.monitor;
            row.noInput = noInput;
            row.hasInput = track.input.has_value();
            if (track.input) {
                row.input = juce::String::fromUTF8(track.input->c_str());
            }
            row.gainDb = track.gain.value();
            row.pan = track.pan.value();
            row.group = track.group;
            row.child = track.group.has_value();
            row.lastChild = row.child && lastChildOf[*track.group] == track.id;
            for (const auto& level : levels) {
                if (level.track == track.id) {
                    row.level.levelDb = level.level.value();
                    row.level.peakDb = level.peak.value();
                }
            }
            if (track.kind == TrackKind::group) {
                row.type = RowType::group;
                row.tint = track.colour ? tintOfHex(track.colour->hex()) : tintOfToken("faixa", 8);
                row.shut = collapsedGroups_.count(track.id) > 0;
                row.childCount = childCount[track.id];
            } else {
                row.type = RowType::track;
                row.number = ++number;
                const int defaultIndex = (row.number - 1) % 8 + 1;
                row.tint = track.colour ? tintOfHex(track.colour->hex()) : tintOfToken("faixa", defaultIndex);
                if (clips.ok()) {
                    std::vector<ClipInfo> mine;
                    for (const auto& clip : clips.value()) {
                        if (clip.track == track.id && !clip.scene) {  // clipes de slot ficam na Session
                            mine.push_back(clip);
                        }
                    }
                    std::sort(mine.begin(), mine.end(), [](const ClipInfo& a, const ClipInfo& b) { return a.start.value < b.start.value; });
                    int index = 0;
                    for (const auto& clip : mine) {
                        ClipPaint paint;
                        paint.id = clip.id;
                        paint.startBars = clip.start.value / kBeatsPerBar;
                        paint.lengthBars = clip.length.value / kBeatsPerBar;
                        paint.name = juce::String::fromUTF8(clip.name.c_str());
                        paint.tint = clip.colour ? tintOfHex(clip.colour->hex()) : tintOfToken("clipe", defaultIndex);
                        paint.muted = track.mute;
                        paint.selected = (selectedClip_ && *selectedClip_ == clip.id) || clipMarks_.count(clip.id) > 0;
                        const auto kind = shapeKindFor(row.name, track.kind == TrackKind::midi);
                        const auto seed = row.number * 10 + index;
                        if (track.kind == TrackKind::midi) {
                            const auto midiKind = kind == ShapeKind::bass ? ShapeKind::bass : kind == ShapeKind::keys ? ShapeKind::keys : ShapeKind::pad;
                            paint.shape = cachedShape(midiKind, true, paint.lengthBars, 0);
                        } else {
                            paint.shape = cachedShape(kind, false, paint.lengthBars, seed);
                        }
                        row.clips.push_back(paint);
                        ++index;
                    }
                }
                clipsOf[track.id] = row.clips;
            }
            row.mode = modes_.count(track.id) ? modes_[track.id] : 1;
            row.selected = (selectedRow_ && *selectedRow_ == track.id) || marked_.count(track.id) > 0;
            rows.push_back(std::move(row));
        }

        // grupo: aberto = um resumo na linha; recolhido = clipes das faixas filhas, uma faixa por linha
        for (auto& row : rows) {
            if (row.type != RowType::group) {
                continue;
            }
            int lane = 0;
            for (const auto& child : rows) {
                if (!child.group || *child.group != row.id) {
                    continue;
                }
                for (auto paint : clipsOf[child.id]) {
                    paint.lane = lane;
                    paint.tint = child.tint;
                    row.summary.push_back(paint);
                }
                ++lane;
            }
        }
    }

    // alturas de destino; grupos mudam a linha de todo o projeto (83 px, como no mockup Main)
    for (auto& row : rows) {
        const bool groupShut = row.child && row.group && collapsedGroups_.count(*row.group) > 0;
        row.full = row.mode == 0 ? kRecolhida : row.mode == 2 ? std::max(kExpandida, linha_) : linha_;
        row.targetH = groupShut ? 0.0f : row.full;
    }

    // animação: linha nova cresce do zero; mudança de altura anima da altura atual; quem sai encolhe
    std::set<Id> present;
    const double now = nowMs();
    const bool animate = animationsEnabled() && !firstRefresh_;
    for (auto& row : rows) {
        present.insert(row.id);
        const float target = row.targetH;
        if (known_.count(row.id) == 0) {
            known_.insert(row.id);
            targets_[row.id] = target;
            if (animate && target > 0.0f) {
                startAnimation(row.id, 0.0f, target, kCriarMs);
            }
        } else if (targets_[row.id] != target) {
            const auto running = anims_.find(row.id);
            const float from = running == anims_.end() ? targets_[row.id] : animated(running->second, now);
            targets_[row.id] = target;
            if (animate) {
                startAnimation(row.id, from, target, row.child ? kGrupoMs : kAlturaMs);
            } else {
                anims_.erase(row.id);
            }
        }
        const auto running = anims_.find(row.id);
        row.shown = running == anims_.end() ? target : animated(running->second, now);
    }
    // linhas que sumiram ficam, sem clique, até encolher
    for (std::size_t old = 0; animate && old < rows_.size(); ++old) {
        RowPaint ghost = rows_[old];
        if (present.count(ghost.id) > 0 || ghost.shown <= 0.0f) {
            continue;
        }
        if (!ghost.removing) {
            ghost.removing = true;
            ghost.targetH = 0.0f;
            ghost.selected = false;
            startAnimation(ghost.id, ghost.shown, 0.0f, kRemoverMs);
            anims_[ghost.id].outCurve = true;
        } else if (anims_.count(ghost.id) == 0) {
            continue;
        }
        present.insert(ghost.id);
        rows.insert(rows.begin() + static_cast<std::ptrdiff_t>(std::min(old, rows.size())), std::move(ghost));
    }
    for (auto it = known_.begin(); it != known_.end();) {
        it = present.count(*it) ? std::next(it) : known_.erase(it);
    }
    for (auto it = targets_.begin(); it != targets_.end();) {
        it = present.count(it->first) ? std::next(it) : targets_.erase(it);
    }
    for (auto it = anims_.begin(); it != anims_.end();) {
        it = present.count(it->first) ? std::next(it) : anims_.erase(it);
    }
    rows_ = std::move(rows);
    firstRefresh_ = false;

    // nada que sumiu continua selecionado, com menu ou em renomeação
    const auto alive = [this](Id id) {
        return std::any_of(rows_.begin(), rows_.end(), [id](const RowPaint& row) {
            return !row.removing && (row.id == id || std::any_of(row.clips.begin(), row.clips.end(),
                                                                 [id](const ClipPaint& clip) { return clip.id == id; }));
        });
    };
    if (selectedRow_ && !alive(*selectedRow_)) {
        selectedRow_.reset();
    }
    if (selectedClip_ && !alive(*selectedClip_)) {
        selectedClip_.reset();
    }
    std::erase_if(clipMarks_, [&alive](Id clip) { return !alive(clip); });
    for (auto it = marked_.begin(); it != marked_.end();) {
        it = alive(*it) ? std::next(it) : marked_.erase(it);
    }
    if (overlayOpen() && !alive(overlayTarget_)) {
        closeOverlay();
    }
    if (rename_ && !alive(renameTarget_)) {
        finishRename(false);
    }

    cursorBars_ = 0.0f;
    if (const auto beats = backend_.transport().beats(); beats.ok()) {
        cursorBars_ = static_cast<float>(std::max(0.0, beats.value().value) / kBeatsPerBar);
    }
    loopOn_ = false;
    if (const auto loop = backend_.transport().loop(); loop.ok()) {
        loopOn_ = loop.value().enabled;
        loopFrom_ = static_cast<float>(loop.value().from.value / kBeatsPerBar);
        loopTo_ = static_cast<float>(loop.value().to.value / kBeatsPerBar);
    }
    if (!anims_.empty()) {
        startTimerHz(60);
    }

    double lastEnd = 0.0;
    for (const auto& row : rows_) {
        for (const auto* clips : {&row.clips, &row.summary}) {
            for (const auto& clip : *clips) {
                lastEnd = std::max(lastEnd, clip.startBars + clip.lengthBars);
            }
        }
    }
    extentBars_ = TimelineZoom::extentFor(lastEnd);
    zoom_.clampScroll(extentBars_);

    juce::String state;
    state << getWidth() << ' ' << cursorBars_ << ' ' << (loopOn_ ? 1 : 0) << ' ' << loopFrom_ << ' ' << loopTo_ << ' '
          << zoom_.visibleBars() << ' ' << zoom_.scrollBars();
    for (const auto& row : rows_) {
        state << '|' << static_cast<juce::int64>(row.id) << ' ' << row.name << ' ' << row.input << ' ' << (row.hasInput ? 1 : 0)
              << (row.muted ? 1 : 0) << (row.solo ? 1 : 0) << (row.armed ? 1 : 0) << (row.selected ? 1 : 0)
              << (row.shut ? 1 : 0) << (row.lastChild ? 1 : 0) << (row.child ? 1 : 0) << ' ' << row.mode << ' ' << row.number
              << ' ' << row.childCount << ' ' << row.shown << ' ' << row.gainDb << ' ' << row.pan << ' '
              << juce::roundToInt(row.level.levelDb * 10.0) << ' ' << juce::roundToInt(row.level.peakDb * 10.0) << ' '
              << row.tint.bg.toString();
        for (const auto* clips : {&row.clips, &row.summary}) {
            for (const auto& clip : *clips) {
                state << ';' << static_cast<juce::int64>(clip.id) << ' ' << clip.startBars << ' ' << clip.lengthBars << ' '
                      << clip.name << ' ' << clip.tint.bg.toString() << (clip.muted ? 1 : 0) << (clip.selected ? 1 : 0);
            }
        }
    }
    if (state != drawn_) {
        drawn_ = state;
        resized();
        repaint();
        body_->repaint();
    }
}

float TimelineView::animated(const Anim& anim, double now) const
{
    const double t = std::clamp((now - anim.start) / anim.duration, 0.0, 1.0);
    const double eased = anim.outCurve ? bezierEase(t, 0.4, 0.0, 0.6, 1.0) : bezierEase(t, 0.3, 0.0, 0.1, 1.0);
    return anim.from + (anim.to - anim.from) * static_cast<float>(eased);
}

void TimelineView::report(const daw::Status& status)
{
    if (!status.ok() && onStatus) {
        onStatus(status);
    }
}

void TimelineView::startAnimation(Id id, float from, float to, double durationMs)
{
    anims_[id] = Anim{from, to, nowMs(), durationMs, false};
    startTimerHz(60);
}

void TimelineView::timerCallback()
{
    const double now = nowMs();
    bool finished = false;
    for (auto it = anims_.begin(); it != anims_.end();) {
        if (now - it->second.start >= it->second.duration) {
            it = anims_.erase(it);
            finished = true;
        } else {
            ++it;
        }
    }
    for (auto& row : rows_) {
        const auto found = anims_.find(row.id);
        row.shown = found == anims_.end() ? row.targetH : animated(found->second, now);
    }
    if (finished) {
        rows_.erase(std::remove_if(rows_.begin(), rows_.end(),
                                   [this](const RowPaint& row) { return row.removing && anims_.count(row.id) == 0; }),
                    rows_.end());
    }
    if (anims_.empty()) {
        stopTimer();
    }
    resized();
    body_->repaint();
}

float TimelineView::bodyHeight() const
{
    float total = 0.0f;
    for (const auto& row : rows_) {
        total += row.shown;
    }
    return total;
}

float TimelineView::rowTop(std::size_t index) const
{
    float top = 0.0f;
    for (std::size_t i = 0; i < index && i < rows_.size(); ++i) {
        top += rows_[i].shown;
    }
    return top;
}

int TimelineView::indexOfRow(Id id) const
{
    for (std::size_t index = 0; index < rows_.size(); ++index) {
        if (rows_[index].id == id) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

void TimelineView::selectRow(Id row, const juce::ModifierKeys& mods)
{
    if (mods.isShiftDown() && selectedRow_ && indexOfRow(*selectedRow_) >= 0 && indexOfRow(row) >= 0) {
        const int a = indexOfRow(*selectedRow_);
        const int b = indexOfRow(row);
        marked_.clear();
        for (int index = std::min(a, b); index <= std::max(a, b); ++index) {
            marked_.insert(rows_[static_cast<std::size_t>(index)].id);
        }
    } else if (mods.isCtrlDown()) {
        if (marked_.empty() && selectedRow_) {
            marked_.insert(*selectedRow_);
        }
        if (!marked_.erase(row)) {
            marked_.insert(row);
        }
        selectedRow_ = row;
    } else {
        if (marked_.count(row) == 0) {
            marked_.clear();
        }
        selectedRow_ = row;
    }
    selectedClip_.reset();
    clipMarks_.clear();
    refresh();
}

void TimelineView::clearSelection()
{
    selectedRow_.reset();
    selectedClip_.reset();
    marked_.clear();
    clipMarks_.clear();
    clickClip_.reset();
    refresh();
}

void TimelineView::selectClip(std::optional<Id> clip)
{
    selectedClip_ = clip;
    marked_.clear();
    clipMarks_.clear();
    refresh();
}

void TimelineView::toggleClipMark(Id clip)
{
    // o primeiro Ctrl+clique soma ao clipe que já estava selecionado
    if (clipMarks_.empty() && selectedClip_ && *selectedClip_ != clip) {
        clipMarks_.insert(*selectedClip_);
    }
    if (!clipMarks_.erase(clip)) {
        clipMarks_.insert(clip);
    }
    selectedClip_ = clip;
    refresh();
}

void TimelineView::noteClipClick(Id clip, double bars)
{
    clickClip_ = clip;
    clickBars_ = std::max(0.0, bars);
}

std::optional<Id> TimelineView::selectedTrack() const
{
    const int index = selectedRow_ ? indexOfRow(*selectedRow_) : -1;
    if (index < 0 || rows_[static_cast<std::size_t>(index)].type != RowType::track) {
        return std::nullopt;
    }
    return selectedRow_;
}

std::vector<Id> TimelineView::clipSelection() const
{
    std::set<Id> ids = clipMarks_;
    if (selectedClip_) {
        ids.insert(*selectedClip_);
    }
    return {ids.begin(), ids.end()};
}

void TimelineView::copySelection()
{
    if (selectedClip_) {
        report(backend_.clipboard().copyClip(*selectedClip_));
    } else if (const auto track = selectedTrack()) {
        report(backend_.clipboard().copyTrack(*track));
    } else {
        report(Error{"selecione um clipe de áudio ou uma faixa"});
    }
}

void TimelineView::cutSelection()
{
    if (!selectedClip_) {
        report(Error{"selecione um clipe de áudio para recortar"});
        return;
    }
    const auto cut = backend_.clipboard().cutClip(*selectedClip_);
    report(cut);
    if (cut.ok()) {
        selectedClip_.reset();
        clipMarks_.clear();
    }
    refresh();
}

void TimelineView::pasteAtCursor()
{
    const auto kind = backend_.clipboard().kind();
    if (!kind.ok()) {
        report(kind.error());
    } else if (kind.value() == ClipboardKind::track) {
        report(backend_.clipboard().pasteTrack(selectedTrack()));  // faixa: abaixo da original
    } else if (kind.value() == ClipboardKind::clip) {
        const auto track = selectedTrack();
        if (!track) {
            report(Error{"selecione a faixa de destino"});
        } else {
            const double at = std::max(0.0, static_cast<double>(cursorBars_)) * kBeatsPerBar;
            report(backend_.clipboard().pasteClip(*track, Beats{at}));  // clipe: na agulha, na faixa selecionada
        }
    } else {
        report(Error{"área de transferência vazia"});
    }
    refresh();
}

void TimelineView::joinSelection()
{
    const auto ids = clipSelection();
    if (ids.size() < 2) {
        report(Error{"marque dois ou mais clipes da mesma faixa (Ctrl+clique)"});
        return;
    }
    const auto joined = backend_.clips().consolidate(ids);
    if (!joined.ok()) {
        report(joined.error());
        return;
    }
    clipMarks_.clear();
    selectedClip_ = joined.value();
    refresh();
}

void TimelineView::splitAtClick()
{
    if (!selectedClip_) {
        report(Error{"selecione um clipe de áudio"});
        return;
    }
    if (!clickClip_ || *clickClip_ != *selectedClip_) {
        report(Error{"clique no clipe, no ponto do corte, e depois Ctrl+E"});
        return;
    }
    const auto split = backend_.clips().split(*selectedClip_, Beats{clickBars_ * kBeatsPerBar});
    if (!split.ok()) {
        report(split.error());
    }
    clickClip_.reset();
    refresh();
}

void TimelineView::visibilityChanged()
{
    if (!isVisible()) {
        closeOverlay();
        finishRename(false);
    }
}

void TimelineView::paint(juce::Graphics& g)
{
    const float width = static_cast<float>(getWidth());
    g.fillAll(token("fundo"));

    g.setColour(token("superficie"));
    g.fillRect(0.0f, 0.0f, width, kBarH);
    g.setColour(token("borda"));
    g.fillRect(0.0f, kBarH - 1.0f, width, 1.0f);
    g.fillRect(headerW_ - 1.0f, 0.0f, 1.0f, kBarH);

    const auto buttonFont = fonts::text(12.0f, 500);
    float x = 8.0f;
    addButton_ = {};
    importButton_ = {};
    for (const auto* label : {"+ Faixa", "Importar \xc3\xa1udio"}) {
        const auto text = juce::String::fromUTF8(label);
        const float w = buttonFont.getStringWidthFloat(text) + 18.0f;
        const juce::Rectangle<float> area{x, 4.0f, w, 24.0f};
        (label[0] == '+' ? addButton_ : importButton_) = area;
        drawKey(g, area, token("superficie-2"));
        drawText(g, text, area, buttonFont, token("texto"), juce::Justification::centred);
        x += w + 6.0f;
    }

    // régua: só na área de clipes; marcas e rótulos em passo que cabe na tela
    g.saveState();
    g.reduceClipRegion(juce::Rectangle<int>{juce::roundToInt(headerW_), 0, juce::roundToInt(width - headerW_), juce::roundToInt(kBarH)});
    if (loopOn_) {
        const float x0 = xOfBars(loopFrom_);
        const float x1 = xOfBars(loopTo_);
        g.setColour(token("destaque"));
        g.fillRoundedRectangle(juce::Rectangle<float>{x0, 0.0f, x1 - x0, 9.0f}, 2.0f);
    }
    const double pxPerBar = areaWidth() / visibleBars();
    const int tickStep = TimelineZoom::ruleStep(pxPerBar, 6.0);
    const int labelStep = TimelineZoom::ruleStep(pxPerBar, 44.0);
    const double last = scrollBars() + visibleBars();
    g.setColour(token("texto-desabilitado"));
    for (auto k = TimelineZoom::firstIndex(scrollBars(), tickStep); static_cast<double>(k * tickStep) <= last; ++k) {
        g.fillRect(xOfBars(static_cast<double>(k * tickStep)), kBarH - 6.0f, 1.0f, 6.0f);
    }
    // rótulo = número do compasso (posição + 1), como antes: 1, 3, 5...
    const auto rulerFont = fonts::text(15.0f, 500);
    for (auto k = TimelineZoom::firstIndex(scrollBars(), labelStep); static_cast<double>(k * labelStep) <= last; ++k) {
        const long long bar = k * labelStep;
        const float left = xOfBars(static_cast<double>(bar)) + 5.0f;
        drawText(g, juce::String(static_cast<juce::int64>(bar + 1)), {left, kBarH - 18.0f, 40.0f, 14.0f}, rulerFont,
                 token("texto-apoio"), juce::Justification::centredLeft);
    }
    const float cursorX = xOfBars(cursorBars_);
    juce::Path cursor;
    cursor.startNewSubPath(3.0f, 0.0f);
    cursor.lineTo(11.0f, 0.0f);
    cursor.quadraticTo(14.0f, 0.0f, 14.0f, 3.0f);
    cursor.lineTo(14.0f, 7.0f);
    cursor.lineTo(7.0f, 15.0f);
    cursor.lineTo(0.0f, 7.0f);
    cursor.lineTo(0.0f, 3.0f);
    cursor.quadraticTo(0.0f, 0.0f, 3.0f, 0.0f);
    cursor.closeSubPath();
    g.setColour(token("cursor"));
    g.fillPath(cursor, juce::AffineTransform::translation(cursorX - 7.0f, kBarH - 15.0f));
    g.restoreState();
}

void TimelineView::resized()
{
    // a largura pedida vale até a área de clipes ficar com 200 px
    const float cap = std::max(draw::kHeaderMinW, std::min(draw::kHeaderMaxW, static_cast<float>(getWidth()) - 200.0f));
    headerW_ = std::clamp(headerPref_, draw::kHeaderMinW, cap);
    const auto area = getLocalBounds().withTrimmedTop(static_cast<int>(kBarH));
    viewport_.setBounds(area);
    const int height = static_cast<int>(std::ceil(bodyHeight()));
    body_->setSize(viewport_.getMaximumVisibleWidth(), std::max(viewport_.getHeight(), height));
    edge_->setBounds(juce::Rectangle<int>{juce::roundToInt(headerW_) - 3, 0, 6, getHeight()});
    if (stemsBar_ != nullptr) {
        stemsBar_->setBounds(juce::Rectangle<int>{getWidth() - ui::StemsBar::kWidth - 16,
                                                  getHeight() - ui::StemsBar::kHeight - 16, ui::StemsBar::kWidth,
                                                  ui::StemsBar::kHeight});
    }
}

void TimelineView::setHeaderWidth(float width, bool persist)
{
    headerPref_ = std::clamp(width, draw::kHeaderMinW, draw::kHeaderMaxW);
    if (persist) {
        ThemeStore::instance().setLayoutWidth("cabecalho-largura", juce::roundToInt(headerPref_));
        ThemeStore::instance().saveSettings();
    }
    resized();
    body_->repaint();
    repaint();
}

void TimelineView::mouseDown(const juce::MouseEvent& e)
{
    if (addButton_.contains(e.position)) {
        addTrack(TrackKind::audio);
    } else if (importButton_.contains(e.position)) {
        importAudio();
    }
}

float TimelineView::areaWidth() const
{
    return std::max(0.0f, static_cast<float>(body_->getWidth()) - headerW_);
}

float TimelineView::xOfBars(double bars) const
{
    return headerW_ + zoom_.xOfBar(bars, areaWidth());
}

double TimelineView::barsAtX(float x) const
{
    return zoom_.barAtX(static_cast<double>(x - headerW_), areaWidth());
}

double TimelineView::barsPerPixel() const
{
    const float area = areaWidth();
    return area > 0.0f ? visibleBars() / static_cast<double>(area) : 0.0;
}

void TimelineView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (!wheelZoomOrScroll(e, wheel)) {
        Component::mouseWheelMove(e, wheel);
    }
}

bool TimelineView::wheelZoomOrScroll(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (!e.mods.isCtrlDown() && !e.mods.isShiftDown()) {
        return false;
    }
    if (dynamic_cast<juce::TextEditor*>(e.eventComponent) != nullptr) {
        return false;
    }
    // Windows pode entregar Shift+roda em deltaX: vale o eixo que mais se moveu
    const float along = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
    if (along == 0.0f) {
        return true;
    }
    // JUCE: com isReversed, delta negativo é roda empurrada para cima; sem isso, positivo é para cima
    const bool up = (wheel.isReversed ? -along : along) > 0.0f;
    if (e.mods.isCtrlDown()) {
        // o compasso sob o mouse fica parado; fora da área (cabeçalho), ancora na borda esquerda
        const float area = areaWidth();
        const double anchor = area > 0.0f ? std::clamp(static_cast<double>(e.position.x - headerW_) / area, 0.0, 1.0) : 0.5;
        zoomView(up ? 1.0 / TimelineZoom::kWheelStep : TimelineZoom::kWheelStep, anchor);
    } else {
        scrollView(up ? -zoom_.scrollStep() : zoom_.scrollStep());  // pedido do dono: para baixo vai ao fim
    }
    return true;
}

void TimelineView::zoomView(double factor, double anchor)
{
    zoom_.zoom(factor, anchor, extentBars_);
    applyView();
}

void TimelineView::zoomByKey(double factor)
{
    const double fraction = zoom_.fractionOf(static_cast<double>(cursorBars_));
    zoomView(factor, fraction >= 0.0 && fraction <= 1.0 ? fraction : 0.5);
}

void TimelineView::scrollView(double bars)
{
    zoom_.scrollBy(bars, extentBars_);
    applyView();
}

void TimelineView::applyView()
{
    repaint();
    body_->repaint();
}

bool TimelineView::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && overlayOpen()) {
        closeOverlay();
        return true;
    }
    if (key == juce::KeyPress::F2Key && selectedRow_) {
        beginRename(*selectedRow_);
        return true;
    }
    // Ctrl+= e Ctrl+- (e os do numérico): zoom; não agem com campo de texto focado
    if (key.getModifiers().isCtrlDown() && !key.getModifiers().isAltDown()
        && dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) == nullptr) {
        const int code = key.getKeyCode();
        if (code == '+' || code == '=' || code == juce::KeyPress::numberPadAdd) {
            zoomByKey(1.0 / TimelineZoom::kKeyStep);
            return true;
        }
        if (code == '-' || code == juce::KeyPress::numberPadSubtract) {
            zoomByKey(TimelineZoom::kKeyStep);
            return true;
        }
    }
    // Área de transferência e corte: não agem com campo de texto focado (Ctrl+C e cia. são do campo)
    if (key.getModifiers().isCtrlDown() && !key.getModifiers().isAltDown() && !key.getModifiers().isShiftDown()
        && dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) == nullptr) {
        switch (juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(key.getKeyCode()))) {
            case 'C': copySelection(); return true;
            case 'X': cutSelection(); return true;
            case 'V': pasteAtCursor(); return true;
            case 'J': joinSelection(); return true;
            case 'E': splitAtClick(); return true;
            default: break;
        }
    }
    if (key.getModifiers().isCtrlDown() && (key.getKeyCode() == 'g' || key.getKeyCode() == 'G')) {
        if (key.getModifiers().isShiftDown()) {
            ungroupSelection();
        } else if (selection().size() >= 2) {  // o atalho agrupa duas ou mais faixas
            groupSelection();
        }
        return true;
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        if (selectedClip_) {
            removeClip(*selectedClip_);
            return true;
        }
        if (selectedRow_ || !marked_.empty()) {
            removeSelection();
            return true;
        }
    }
    return false;
}

std::vector<Id> TimelineView::selection() const
{
    std::vector<Id> ids;
    for (const auto& row : rows_) {
        if (!row.removing && (marked_.empty() ? selectedRow_ && *selectedRow_ == row.id : marked_.count(row.id) > 0)) {
            ids.push_back(row.id);
        }
    }
    return ids;
}

void TimelineView::groupSelection()
{
    std::vector<Id> ids;
    int groups = 0;
    for (const auto& row : rows_) {
        groups += row.type == RowType::group ? 1 : 0;
    }
    for (const auto id : selection()) {
        if (rows_[static_cast<std::size_t>(indexOfRow(id))].type == RowType::track) {
            ids.push_back(id);
        }
    }
    if (ids.empty()) {
        return;
    }
    const auto added = backend_.groups().add("Grupo " + std::to_string(groups + 1), ids);
    if (added.ok()) {
        marked_.clear();
        selectedRow_ = added.value();
    } else {
        report(Error{added.error().message});
    }
    refresh();
}

void TimelineView::ungroupSelection()
{
    if (selectedRow_) {
        const int index = indexOfRow(*selectedRow_);
        if (index >= 0) {
            const auto& row = rows_[static_cast<std::size_t>(index)];
            const auto group = row.type == RowType::group ? std::optional<Id>{row.id} : row.group;
            if (group) {
                report(backend_.groups().remove(*group));
                refresh();
            }
        }
    }
}

void TimelineView::removeSelection()
{
    for (const auto id : selection()) {
        const auto status = backend_.tracks().remove(id);
        // faixa que já saiu junto com o grupo dela não é erro
        if (!status.ok() && indexOfRow(id) >= 0 && !rows_[static_cast<std::size_t>(indexOfRow(id))].child) {
            report(status);
        }
    }
    marked_.clear();
    selectedRow_.reset();
    refresh();
}

void TimelineView::addTrack(TrackKind kind)
{
    const int count = static_cast<int>(rows_.size()) + 1;
    const std::string name = (kind == TrackKind::midi ? "MIDI " : "\xc3\x81udio ") + std::to_string(count);
    if (const auto added = backend_.tracks().add(kind, name); added.ok()) {
        selectedRow_ = added.value();
        selectedClip_.reset();
        marked_.clear();
    } else {
        report(Error{added.error().message});
    }
    refresh();
}

void TimelineView::importAudio()
{
    chooseFile();
}

void TimelineView::chooseFile()
{
    chooser_ = std::make_unique<juce::FileChooser>(juce::String::fromUTF8("Importar \xc3\xa1udio"), juce::File{},
                                                  "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this](const juce::FileChooser& chooser) {
                              const auto file = chooser.getResult();
                              if (!file.existsAsFile()) {
                                  return;
                              }
                              // faixa de destino: a selecionada se for de áudio, senão a primeira de áudio
                              std::optional<Id> track;
                              for (const auto& row : rows_) {
                                  if (row.type == RowType::track && row.kind == TrackKind::audio &&
                                      (!track || (selectedRow_ && *selectedRow_ == row.id))) {
                                      track = row.id;
                                  }
                              }
                              importFile(file, track, 0.0);
                          });
}

void TimelineView::importFile(const juce::File& file, std::optional<Id> track, double bars)
{
    if (!track) {
        const auto added = backend_.tracks().add(TrackKind::audio, file.getFileNameWithoutExtension().toStdString());
        if (!added.ok()) {
            report(Error{added.error().message});
            return;
        }
        track = added.value();
    }
    // o caminho é UTF-8: passar std::string direto ao filesystem quebra nomes com acento no Windows
    const auto utf8 = file.getFullPathName().toStdString();
    const std::filesystem::path path{std::u8string{utf8.begin(), utf8.end()}};
    if (const auto clip = backend_.clips().importAudio(*track, path, Beats{bars * kBeatsPerBar}); !clip.ok()) {
        report(Error{clip.error().message});
    }
    refresh();
}

bool TimelineView::isInterestedInFileDrag(const juce::StringArray& files)
{
    return std::any_of(files.begin(), files.end(), [](const juce::String& name) {
        return juce::File{name}.hasFileExtension("wav;aif;aiff;flac;mp3;ogg");
    });
}

void TimelineView::filesDropped(const juce::StringArray& files, int x, int y)
{
    // posição do mouse: tempo (início do compasso apontado) e faixa sob o cursor
    const double pointed = std::max(0.0, barsAtX(static_cast<float>(x)));
    const double bars = std::max(0.0, std::floor(pointed));
    const float inBody = static_cast<float>(y) - draw::kBarH + static_cast<float>(viewport_.getViewPositionY());
    std::optional<Id> target;
    float top = 0.0f;
    for (const auto& row : rows_) {
        if (inBody >= top && inBody < top + row.shown && row.type == RowType::track && row.kind == TrackKind::audio) {
            target = row.id;
        }
        top += row.shown;
    }
    for (const auto& name : files) {
        const juce::File dropped{name};
        if (dropped.hasFileExtension("wav;aif;aiff;flac;mp3;ogg")) {
            importFile(dropped, target, bars);
            target.reset();  // os demais vão cada um para uma faixa nova
        }
    }
}

void TimelineView::toggleGroupCollapsed(Id group)
{
    if (!collapsedGroups_.erase(group)) {
        collapsedGroups_.insert(group);
    }
    refresh();
}

void TimelineView::toggleTrackCollapsed(Id track)
{
    const bool collapsed = modes_.count(track) && modes_[track] == 0;
    modes_[track] = collapsed ? 1 : 0;
    refresh();
}

void TimelineView::resizeTrack(Id track, float height)
{
    const int mode = height < 50.0f ? 0 : height < 135.0f ? 1 : 2;  // encaixes do design
    if (mode != (modes_.count(track) ? modes_[track] : 1)) {
        modes_[track] = mode;
        refresh();
    }
}

void TimelineView::setMute(Id track, bool muted)
{
    report(backend_.mixer().setMute(track, muted));
    refresh();
}

void TimelineView::setMonitor(Id track, MonitorMode mode)
{
    report(backend_.tracks().setMonitor(track, mode));
    refresh();
}

void TimelineView::setSolo(Id track, bool solo)
{
    report(backend_.mixer().setSolo(track, solo));
    refresh();
}

void TimelineView::arm(Id track, bool armed)
{
    report(backend_.tracks().arm(track, armed));
    refresh();
}

bool TimelineView::setGain(Id track, double db, bool continuing)
{
    const auto gain = GainDb::from(db);
    const bool ok = gain && backend_.mixer().setGain(track, *gain, continuing).ok();
    refresh();
    return ok;
}

bool TimelineView::setPan(Id track, double pan, bool continuing)
{
    const auto value = Pan::from(pan);
    const bool ok = value && backend_.mixer().setPan(track, *value, continuing).ok();
    refresh();
    return ok;
}

void TimelineView::resetPeak(Id track)
{
    report(backend_.levels().resetPeak(track));
    refresh();
}

void TimelineView::resetAllPeaks()
{
    for (const auto& level : backend_.levels().levels()) {
        backend_.levels().resetPeak(level.track);
    }
    refresh();
}

void TimelineView::moveToGroup(Id track, std::optional<Id> group)
{
    report(backend_.groups().move(track, group));
    refresh();
}

void TimelineView::beginRename(Id track)
{
    const int index = indexOfRow(track);
    if (index < 0) {
        return;
    }
    const auto& row = rows_[static_cast<std::size_t>(index)];
    const float left = row.child ? 62.0f + kSpine : 62.0f;
    const juce::Rectangle<int> area{static_cast<int>(left), static_cast<int>(kBarH + rowTop(static_cast<std::size_t>(index)) + 4.0f - viewport_.getViewPositionY()), 110, 22};
    beginRenameEditor(track, area);
}

void TimelineView::beginRenameEditor(Id track, juce::Rectangle<int> area)
{
    finishRename(false);
    renameTarget_ = track;
    rename_ = std::make_unique<juce::TextEditor>();
    rename_->setFont(fonts::text(14.0f, 600));
    rename_->setColour(juce::TextEditor::backgroundColourId, token("campo"));
    rename_->setColour(juce::TextEditor::textColourId, token("texto"));
    rename_->setColour(juce::TextEditor::outlineColourId, token("selecao"));
    rename_->setColour(juce::TextEditor::focusedOutlineColourId, token("selecao"));
    const auto& row = rows_[static_cast<std::size_t>(indexOfRow(track))];
    rename_->setText(row.name, false);
    rename_->setBounds(area);
    rename_->onReturnKey = [this] { finishRename(true); };
    rename_->onEscapeKey = [this] { finishRename(false); };
    rename_->onFocusLost = [this] { finishRename(true); };
    addAndMakeVisible(*rename_);
    rename_->grabKeyboardFocus();
    rename_->setHighlightedRegion({0, rename_->getText().length()});
}

void TimelineView::finishRename(bool commit)
{
    if (!rename_) {
        return;
    }
    const auto text = rename_->getText();
    const Id target = renameTarget_;
    auto* editor = rename_.release();
    editor->onReturnKey = editor->onEscapeKey = editor->onFocusLost = nullptr;
    removeChildComponent(editor);
    juce::MessageManager::callAsync([editor] { delete editor; });
    if (commit && text.isNotEmpty()) {
        report(backend_.tracks().rename(target, text.toStdString()));
    }
    refresh();
}

void TimelineView::removeTrack(Id track)
{
    report(backend_.tracks().remove(track));
    refresh();
}

void TimelineView::removeClip(Id clip)
{
    report(backend_.clips().remove(clip));
    selectedClip_.reset();
    refresh();
}

void TimelineView::moveClip(Id clip, Id track, double startBars)
{
    report(backend_.clips().move(clip, track, Beats{std::max(0.0, startBars) * kBeatsPerBar}));
    refresh();
}

void TimelineView::ungroupTrack(Id track)
{
    report(backend_.groups().move(track, std::nullopt));
    refresh();
}

void TimelineView::closeOverlay(juce::Component* which)
{
    for (auto it = overlays_.begin(); it != overlays_.end();) {
        if (which == nullptr || it->get() == which) {
            auto* component = it->release();
            removeChildComponent(component);
            juce::MessageManager::callAsync([component] { delete component; });
            it = overlays_.erase(it);
        } else {
            ++it;
        }
    }
}

void TimelineView::showOverlay(std::unique_ptr<juce::Component> component, juce::Point<int> at)
{
    overlays_.push_back(std::move(component));
    auto& added = *overlays_.back();
    // nunca sai da tela (janelas pequenas, linhas do fim)
    added.setTopLeftPosition(juce::jlimit(0, std::max(0, getWidth() - added.getWidth()), at.x),
                             juce::jlimit(0, std::max(0, getHeight() - added.getHeight()), at.y));
    addAndMakeVisible(added);
    added.toFront(false);
}

void TimelineView::openMenu(Id row)
{
    const int index = indexOfRow(row);
    if (index >= 0) {
        openOverlay(rows_[static_cast<std::size_t>(index)].type == RowType::group && marked_.size() < 2 ? Overlay::groupMenu
                                                                                                     : Overlay::trackMenu,
                    row);
    }
}

void TimelineView::openOverlay(Overlay kind, Id target)
{
    const bool clipTarget = kind == Overlay::clipMenu || kind == Overlay::colourClip;
    const int index = clipTarget ? indexOfClipRow(target) : indexOfRow(target);
    if (index < 0) {
        return;
    }
    overlayTarget_ = target;
    const int rowY = static_cast<int>(kBarH + rowTop(static_cast<std::size_t>(index))) - viewport_.getViewPositionY();

    if (kind == Overlay::colourTrack || kind == Overlay::colourClip) {
        const bool isClip = kind == Overlay::colourClip;
        juce::String title;
        std::optional<juce::Colour> current;
        int x = 46;
        if (isClip) {
            title = "Cor de " + clipName(target);
            x = clipMenuX(target) - 304;
        } else {
            const auto& row = rows_[static_cast<std::size_t>(index)];
            title = "Cor de " + row.name;
            current = row.tint.bg;
        }
        // só uma seletora de cor por vez; os menus continuam abertos
        for (auto it = overlays_.begin(); it != overlays_.end();) {
            if (dynamic_cast<ColourPicker*>(it->get()) != nullptr) {
                auto* component = it->release();
                removeChildComponent(component);
                juce::MessageManager::callAsync([component] { delete component; });
                it = overlays_.erase(it);
            } else {
                ++it;
            }
        }
        auto picker = std::make_unique<ColourPicker>(title, current, isClip,
                                                     [this, target, isClip](std::optional<juce::Colour> colour) {
                                                         std::optional<Colour> value;
                                                         if (colour) {
                                                             value = Colour::from(hexName(*colour).toStdString());
                                                         }
                                                         if (isClip) {
                                                             report(backend_.clips().setColour(target, value));
                                                         } else if (marked_.size() > 1 && marked_.count(target) > 0) {
                                                             for (const auto id : selection()) {
                                                                 report(backend_.tracks().setColour(id, value));
                                                             }
                                                         } else {
                                                             report(backend_.tracks().setColour(target, value));
                                                         }
                                                         refresh();
                                                     });
        auto* raw = picker.get();
        juce::Component::SafePointer<juce::Component> safe{raw};
        picker->onDone = [this, safe] {
            juce::MessageManager::callAsync([this, safe] {
                if (safe != nullptr) {
                    closeOverlay(safe.getComponent());
                }
            });
        };
        showOverlay(std::move(picker), {x, rowY + 44});
        return;
    }

    std::vector<MenuPanel::Item> items;
    int x = 262;
    int dy = 44;
    if (kind == Overlay::trackMenu && marked_.size() > 1 && marked_.count(target) > 0) {
        const juce::String count{static_cast<int>(selection().size())};
        items.push_back({"Agrupar " + count + " faixas", "Ctrl+G", true, false, [this] { groupSelection(); }});
        items.push_back({"Cor", ">", true, true, [this, target] { openOverlay(Overlay::colourTrack, target); }});
        items.push_back({"Apagar " + count + " faixas", "Del", true, false, [this] { removeSelection(); }});
    } else if (kind == Overlay::groupMenu) {
        const auto& row = rows_[static_cast<std::size_t>(index)];
        const auto group = target;
        items.push_back({"Renomear", "F2", true, false, [this, group] { beginRename(group); }});
        items.push_back({"Cor", ">", true, true, [this, group] { openOverlay(Overlay::colourTrack, group); }});
        items.push_back({row.shut ? "Expandir" : "Recolher", "", true, false, [this, group] { toggleGroupCollapsed(group); }});
        items.push_back({"Desagrupar", "Ctrl+Shift+G", true, false, [this, group] {
                             report(backend_.groups().remove(group));
                             refresh();
                         }});
    } else if (kind == Overlay::trackMenu) {
        const auto& row = rows_[static_cast<std::size_t>(index)];
        const auto track = target;
        items.push_back({"Renomear", "F2", true, false, [this, track] { beginRename(track); }});
        items.push_back({row.mode == 0 ? "Altura normal" : "Recolher", "", true, false, [this, track] { toggleTrackCollapsed(track); }});
        items.push_back({"Entrada: " + (row.hasInput ? row.input : juce::String::fromUTF8("Padrão")), "", true, true,
                         [this, track] { openOverlay(Overlay::inputMenu, track); }});
        if (row.child) {
            items.push_back({"Tirar do grupo", "", true, false, [this, track] { ungroupTrack(track); }});
        }
        items.push_back({"Remover faixa", "Del", true, false, [this, track] { removeTrack(track); }});
    } else if (kind == Overlay::inputMenu) {
        const auto& row = rows_[static_cast<std::size_t>(index)];
        const auto track = target;
        const bool midi = row.kind == TrackKind::midi;
        x = static_cast<int>(headerW_) - 107;  // sob a entrada da faixa (campo à direita do cabeçalho)
        dy = 26;
        items.push_back({juce::String::fromUTF8("Padr\xc3\xa3o"), "", true, false, [this, track] {
                             report(backend_.tracks().setInput(track, std::nullopt));
                             refresh();
                         }});
        if (const auto devices = backend_.devices().list(); devices.ok()) {
            for (const auto& device : devices.value()) {
                if (!device.input || device.midi != midi) {
                    continue;
                }
                const auto name = device.name;
                items.push_back({juce::String::fromUTF8(name.c_str()), "", true, false, [this, track, name] {
                                     report(backend_.tracks().setInput(track, name));
                                     refresh();
                                 }});
            }
        }
    } else if (kind == Overlay::clipMenu) {
        const auto clip = target;
        x = clipMenuX(clip);
        dy = 44;
        items.push_back({"Abrir no piano roll", "", false, false, nullptr});
        items.push_back({"Cor", ">", true, true, [this, clip] { openOverlay(Overlay::colourClip, clip); }});
        items.push_back({juce::String::fromUTF8("Voltar \xc3\xa0 cor da faixa"), "", true, false, [this, clip] {
                             report(backend_.clips().setColour(clip, std::nullopt));
                             refresh();
                         }});
        const bool isAudio = std::any_of(rows_.begin(), rows_.end(), [clip](const RowPaint& row) {
            return row.type == RowType::track && row.kind == TrackKind::audio
                   && std::any_of(row.clips.begin(), row.clips.end(), [clip](const ClipPaint& c) { return c.id == clip; });
        });
        if (isAudio) {
            items.push_back({"Separar Stems", "", true, false, [this, clip] { openStemsDialog(clip); }});
        }
        items.push_back({"Apagar clipe", "Del", true, false, [this, clip] { removeClip(clip); }});
        auto menu = std::make_unique<MenuPanel>(std::move(items));
        auto* raw = menu.get();
        juce::Component::SafePointer<juce::Component> safe{raw};
        menu->onDone = [this, safe] {
            juce::MessageManager::callAsync([this, safe] {
                if (safe != nullptr) {
                    closeOverlay(safe.getComponent());
                }
            });
        };
        showOverlay(std::move(menu), {x, rowY + dy});
        return;
    } else {
        return;
    }

    auto menu = std::make_unique<MenuPanel>(std::move(items));
    auto* raw = menu.get();
    juce::Component::SafePointer<juce::Component> safe{raw};
    menu->onDone = [this, safe] {
        juce::MessageManager::callAsync([this, safe] {
            if (safe != nullptr) {
                closeOverlay(safe.getComponent());
            }
        });
    };
    showOverlay(std::move(menu), {x, rowY + dy});
}

void TimelineView::openStemsDialog(Id clip)
{
    auto dialog = std::make_unique<ui::StemsDialog>(backend_, clip);
    auto* raw = dialog.get();
    dialog->setSize(320, dialog->getHeight());
    juce::Component::SafePointer<juce::Component> safe{raw};
    juce::Component::SafePointer<TimelineView> self{this};
    dialog->onDone = [self, safe] {
        juce::MessageManager::callAsync([self, safe] {
            if (self != nullptr && safe != nullptr) {
                self->closeOverlay(safe.getComponent());
            }
        });
    };
    showOverlay(std::move(dialog), {80, 60});
}

juce::String TimelineView::clipName(Id clip) const
{
    for (const auto& row : rows_) {
        for (const auto& paint : row.clips) {
            if (paint.id == clip) {
                return paint.name;
            }
        }
    }
    return {};
}

int TimelineView::indexOfClipRow(Id clip) const
{
    for (std::size_t index = 0; index < rows_.size(); ++index) {
        for (const auto& paint : rows_[index].clips) {
            if (paint.id == clip) {
                return static_cast<int>(index);
            }
        }
    }
    return -1;
}

int TimelineView::clipMenuX(Id clip) const
{
    for (const auto& row : rows_) {
        for (const auto& paint : row.clips) {
            if (paint.id == clip) {
                return static_cast<int>(xOfBars(paint.startBars + paint.lengthBars));
            }
        }
    }
    return 262;
}

void TimelineView::applyScene(Scene scene)
{
    refresh();
    std::optional<Id> group;
    std::optional<Id> firstTrack;
    std::optional<Id> firstClip;
    for (const auto& row : rows_) {
        if (row.type == RowType::group && !group) {
            group = row.id;
        }
        if (row.type == RowType::track && !firstTrack && row.name == "Teclado") {
            firstTrack = row.id;
            if (!row.clips.empty()) {
                firstClip = row.clips.front().id;
            }
        }
    }
    collapsedGroups_.clear();
    modes_.clear();
    marked_.clear();
    selectedRow_.reset();
    if (scene == Scene::groupCollapsed && group) {
        collapsedGroups_.insert(*group);
    }
    if (scene == Scene::heights) {
        int order = 0;
        for (const auto& row : rows_) {
            if (row.type == RowType::track && order < 2) {
                modes_[row.id] = order++ == 0 ? 0 : 2;
            }
        }
    }
    refresh();
    // estado final: alturas sem animação, para o snapshot
    anims_.clear();
    stopTimer();
    rows_.erase(std::remove_if(rows_.begin(), rows_.end(), [](const RowPaint& row) { return row.removing; }), rows_.end());
    for (auto& row : rows_) {
        row.shown = row.targetH;
    }
    resized();
    repaint();
    switch (scene) {
        case Scene::selection:
            marked_.clear();
            for (const auto& row : rows_) {
                if (row.type == RowType::track && marked_.size() < 2) {
                    marked_.insert(row.id);
                    selectedRow_ = row.id;
                }
            }
            refresh();
            if (selectedRow_) {
                openOverlay(Overlay::trackMenu, *selectedRow_);
            }
            break;
        case Scene::groupMenu:
            if (group) {
                openOverlay(Overlay::groupMenu, *group);
            }
            break;
        case Scene::colourTrack:
            if (firstTrack) {
                openOverlay(Overlay::colourTrack, *firstTrack);
            }
            break;
        case Scene::colourClip:
            if (firstClip) {
                openOverlay(Overlay::clipMenu, *firstClip);
                openOverlay(Overlay::colourClip, *firstClip);
            }
            break;
        default:
            break;
    }
}
}  // namespace daw::ui
