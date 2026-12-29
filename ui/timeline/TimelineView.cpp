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
#include "ui/timeline/TimelineBody.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TimelinePopups.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace daw::ui {
using namespace draw;

namespace {
constexpr double kAlturaMs = 180.0;  // altura (altura de faixa e recolher)
constexpr double kGrupoMs = 200.0;   // grupo (faixas dentro do grupo)
constexpr double kCriarMs = 200.0;   // criar faixa

TimelineView::Tint tintOfToken(const juce::String& prefix, int number)
{
    const auto name = prefix + "-" + juce::String(number);
    return TimelineView::Tint{token(name), token(name + "-texto"), token(name)};
}

// Cor escolhida pelo usuário: texto escuro ou claro pela luminância; contorno quando a cor é quase preta.
TimelineView::Tint tintOfHex(const std::string& hex)
{
    const auto colour = hexColour(hex);
    const auto luminance = relativeLuminance(colour);
    return TimelineView::Tint{colour, luminance > 0.179 ? token("cor-texto-escuro") : token("cor-texto-claro"),
                              luminance < 0.12 ? token("cor-contorno") : colour};
}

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

TimelineView::TimelineView(Backend& backend) : backend_(backend), body_(std::make_unique<TimelineBody>(*this))
{
    viewport_.setViewedComponent(body_.get(), false);
    viewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport_);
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
                row.collapsed = collapsedGroups_.count(track.id) > 0;
                row.childCount = childCount[track.id];
            } else {
                row.type = RowType::track;
                row.number = ++number;
                const int defaultIndex = (row.number - 1) % 8 + 1;
                row.tint = track.colour ? tintOfHex(track.colour->hex()) : tintOfToken("faixa", defaultIndex);
                row.collapsed = collapsedTracks_.count(track.id) > 0;
                if (clips.ok()) {
                    std::vector<ClipInfo> mine;
                    for (const auto& clip : clips.value()) {
                        if (clip.track == track.id) {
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
                        paint.selected = selectedClip_ && *selectedClip_ == clip.id;
                        const auto kind = shapeKindFor(row.name, track.kind == TrackKind::midi);
                        const auto seed = row.number * 10 + index;
                        if (track.kind == TrackKind::midi) {
                            const auto midiKind = kind == ShapeKind::bass ? ShapeKind::bass : kind == ShapeKind::keys ? ShapeKind::keys : ShapeKind::pad;
                            paint.shape = midiShape(midiKind, paint.lengthBars);
                        } else {
                            paint.shape = waveShape(kind, paint.lengthBars, seed);
                        }
                        row.clips.push_back(paint);
                        ++index;
                    }
                }
                clipsOf[track.id] = row.clips;
            }
            row.selected = selectedRow_ && *selectedRow_ == track.id;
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
        if (groupShut) {
            row.targetH = 0.0f;
        } else if (row.type == RowType::track && row.collapsed) {
            row.targetH = kRecolhida;
        } else {
            row.targetH = linha_;
        }
    }

    // animação: linha nova cresce do zero; mudança de altura anima da altura atual
    std::set<Id> present;
    const double now = nowMs();
    for (auto& row : rows) {
        present.insert(row.id);
        const float target = row.targetH;
        const bool animate = animationsEnabled() && !firstRefresh_;
        if (known_.count(row.id) == 0) {
            known_.insert(row.id);
            if (animate && target > 0.0f) {
                startAnimation(row.id, 0.0f, target, kCriarMs);
            }
            targets_[row.id] = target;
        } else if (targets_[row.id] != target) {
            const float current = anims_.count(row.id) ? 0.0f : 0.0f;
            (void)current;
            const float from = [&] {
                const auto found = anims_.find(row.id);
                if (found == anims_.end()) {
                    return targets_[row.id];
                }
                const auto& a = found->second;
                const double t = std::clamp((now - a.start) / a.duration, 0.0, 1.0);
                return a.from + (a.to - a.from) * static_cast<float>(bezierEase(t, 0.3, 0.0, 0.1, 1.0));
            }();
            targets_[row.id] = target;
            if (animate) {
                startAnimation(row.id, from, target, row.child ? kGrupoMs : kAlturaMs);
            } else {
                anims_.erase(row.id);
            }
        }
        row.shown = [&] {
            const auto found = anims_.find(row.id);
            if (found == anims_.end()) {
                return targets_[row.id];
            }
            const auto& a = found->second;
            const double t = std::clamp((now - a.start) / a.duration, 0.0, 1.0);
            return a.from + (a.to - a.from) * static_cast<float>(bezierEase(t, 0.3, 0.0, 0.1, 1.0));
        }();
    }
    // linhas que sumiram saem sem animação (ver remoção no relatório)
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
    resized();
    repaint();
}

void TimelineView::startAnimation(Id id, float from, float to, double durationMs)
{
    anims_[id] = Anim{from, to, nowMs(), durationMs, false};
    startTimerHz(60);
}

void TimelineView::timerCallback()
{
    const double now = nowMs();
    for (auto it = anims_.begin(); it != anims_.end();) {
        if (now - it->second.start >= it->second.duration) {
            it = anims_.erase(it);
        } else {
            ++it;
        }
    }
    for (auto& row : rows_) {
        const auto found = anims_.find(row.id);
        if (found == anims_.end()) {
            row.shown = row.targetH;
            continue;
        }
        const auto& a = found->second;
        const double t = std::clamp((now - a.start) / a.duration, 0.0, 1.0);
        row.shown = a.from + (a.to - a.from) * static_cast<float>(bezierEase(t, 0.3, 0.0, 0.1, 1.0));
    }
    if (anims_.empty()) {
        stopTimer();
    }
    resized();
    repaint();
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

void TimelineView::selectRow(std::optional<Id> row)
{
    selectedRow_ = row;
    selectedClip_.reset();
    refresh();
}

void TimelineView::selectClip(std::optional<Id> clip)
{
    selectedClip_ = clip;
    refresh();
}

void TimelineView::paint(juce::Graphics& g)
{
    const float width = static_cast<float>(getWidth());
    const float areaWidth = width - kHeaderW;
    g.fillAll(token("fundo"));

    g.setColour(token("superficie"));
    g.fillRect(0.0f, 0.0f, width, kBarH);
    g.setColour(token("borda"));
    g.fillRect(0.0f, kBarH - 1.0f, width, 1.0f);
    g.fillRect(kHeaderW - 1.0f, 0.0f, 1.0f, kBarH);

    const auto buttonFont = fonts::text(12.0f, 500);
    float x = 8.0f;
    addButton_ = {};
    importButton_ = {};
    for (const auto* label : {"+ Faixa", "Importar \xc3\xa1udio"}) {
        const auto text = juce::String::fromUTF8(label);
        const float w = buttonFont.getStringWidthFloat(text) + 18.0f;
        const juce::Rectangle<float> area{x, 4.0f, w, 24.0f};
        (label[0] == '+' ? addButton_ : importButton_) = area;
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(area, 3.0f);
        drawText(g, text, area, buttonFont, token("texto"), juce::Justification::centred);
        x += w + 6.0f;
    }

    if (loopOn_) {
        const float x0 = kHeaderW + loopFrom_ / kBars * areaWidth;
        const float x1 = kHeaderW + loopTo_ / kBars * areaWidth;
        g.setColour(token("destaque"));
        g.fillRoundedRectangle(juce::Rectangle<float>{x0, 0.0f, x1 - x0, 9.0f}, 2.0f);
    }
    g.setColour(token("texto-desabilitado"));
    for (int bar = 0; bar < 32; ++bar) {
        g.fillRect(kHeaderW + static_cast<float>(bar) / kBars * areaWidth, kBarH - 6.0f, 1.0f, 6.0f);
    }
    const auto rulerFont = fonts::number(15.0f, 500);
    for (int bar = 1; bar <= 31; bar += 2) {
        const float left = kHeaderW + static_cast<float>(bar - 1) / kBars * areaWidth + 5.0f;
        drawText(g, juce::String(bar), {left, kBarH - 18.0f, 40.0f, 14.0f}, rulerFont, token("texto-apoio"),
                 juce::Justification::centredLeft);
    }
    const float cursorX = kHeaderW + cursorBars_ / kBars * areaWidth;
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
}

void TimelineView::resized()
{
    const auto area = getLocalBounds().withTrimmedTop(static_cast<int>(kBarH));
    viewport_.setBounds(area);
    const int height = static_cast<int>(std::ceil(bodyHeight()));
    body_->setSize(viewport_.getMaximumVisibleWidth(), std::max(viewport_.getHeight(), height));
}

void TimelineView::mouseDown(const juce::MouseEvent& e)
{
    if (addButton_.contains(e.position)) {
        addTrack(TrackKind::audio);
    } else if (importButton_.contains(e.position)) {
        importAudio();
    }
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
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        if (selectedClip_) {
            removeClip(*selectedClip_);
            return true;
        }
        if (selectedRow_) {
            removeTrack(*selectedRow_);
            return true;
        }
    }
    return false;
}

void TimelineView::addTrack(TrackKind kind)
{
    const int count = static_cast<int>(rows_.size()) + 1;
    const std::string name = (kind == TrackKind::midi ? "MIDI " : "\xc3\x81udio ") + std::to_string(count);
    if (const auto added = backend_.tracks().add(kind, name); added.ok()) {
        selectedRow_ = added.value();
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
                              // faixa de destino: a selecionada se for de áudio, senão a primeira de áudio; sem nenhuma, cria uma
                              Id track = 0;
                              bool found = false;
                              for (const auto& row : rows_) {
                                  if (row.type == RowType::track && row.kind == TrackKind::audio &&
                                      (!found || (selectedRow_ && *selectedRow_ == row.id))) {
                                      track = row.id;
                                      found = true;
                                  }
                              }
                              if (!found) {
                                  if (const auto added = backend_.tracks().add(TrackKind::audio, "\xc3\x81udio 1"); added.ok()) {
                                      track = added.value();
                                  }
                              }
                              backend_.clips().importAudio(track, file.getFullPathName().toStdString(), Beats{0.0});
                              refresh();
                          });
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
    if (!collapsedTracks_.erase(track)) {
        collapsedTracks_.insert(track);
    }
    refresh();
}

void TimelineView::beginRename(Id track)
{
    const int index = indexOfRow(track);
    if (index < 0) {
        return;
    }
    const auto& row = rows_[static_cast<std::size_t>(index)];
    if (row.type == RowType::group) {
        return;  // grupos não têm porta de renomear: desabilitado
    }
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
    removeChildComponent(editor);
    juce::MessageManager::callAsync([editor] { delete editor; });
    if (commit && text.isNotEmpty()) {
        backend_.tracks().rename(target, text.toStdString());
    }
    refresh();
}

void TimelineView::removeTrack(Id track)
{
    backend_.tracks().remove(track);
    if (selectedRow_ && *selectedRow_ == track) {
        selectedRow_.reset();
    }
    refresh();
}

void TimelineView::removeClip(Id clip)
{
    backend_.clips().remove(clip);
    selectedClip_.reset();
    refresh();
}

void TimelineView::moveClip(Id clip, Id track, double startBars)
{
    backend_.clips().move(clip, track, Beats{std::max(0.0, startBars) * kBeatsPerBar});
    refresh();
}

void TimelineView::ungroupTrack(Id track)
{
    backend_.groups().move(track, std::nullopt);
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
    added.setTopLeftPosition(at);
    addAndMakeVisible(added);
    added.toFront(false);
}

void TimelineView::openOverlay(Overlay kind, Id target)
{
    const int index = indexOfRow(target);
    if (index < 0 && kind != Overlay::clipMenu && kind != Overlay::colourClip) {
        return;
    }
    const int rowY = static_cast<int>(kBarH + (index < 0 ? 0.0f : rowTop(static_cast<std::size_t>(index))) - viewport_.getViewPositionY());

    if (kind == Overlay::colourTrack || kind == Overlay::colourClip) {
        const bool isClip = kind == Overlay::colourClip;
        juce::String title;
        std::optional<juce::Colour> current;
        int x = 46;
        if (isClip) {
            title = "Cor de " + clipName(target);
            x = clipMenuX(target) - 304;
        } else if (index >= 0) {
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
                                                             backend_.clips().setColour(target, value);
                                                         } else {
                                                             backend_.tracks().setColour(target, value);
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
    if (kind == Overlay::groupMenu && index >= 0) {
        const auto& row = rows_[static_cast<std::size_t>(index)];
        const auto group = target;
        items.push_back({"Renomear", "F2", false, false, nullptr});
        items.push_back({"Cor", ">", true, true, [this, group] { openOverlay(Overlay::colourTrack, group); }});
        items.push_back({row.collapsed ? "Expandir" : "Recolher", "", true, false, [this, group] { toggleGroupCollapsed(group); }});
        items.push_back({"Desagrupar", "Ctrl+Shift+G", true, false, [this, group] {
                             backend_.groups().remove(group);
                             refresh();
                         }});
    } else if (kind == Overlay::trackMenu && index >= 0) {
        const auto& row = rows_[static_cast<std::size_t>(index)];
        const auto track = target;
        items.push_back({"Renomear", "F2", true, false, [this, track] { beginRename(track); }});
        items.push_back({row.collapsed ? "Altura normal" : "Recolher", "", true, false, [this, track] { toggleTrackCollapsed(track); }});
        items.push_back({"Entrada: " + (row.hasInput ? row.input : juce::String::fromUTF8("Sem entrada")), "", true, true,
                         [this, track] { openOverlay(Overlay::inputMenu, track); }});
        if (row.child) {
            items.push_back({"Tirar do grupo", "", true, false, [this, track] { ungroupTrack(track); }});
        }
        items.push_back({"Remover faixa", "Del", true, false, [this, track] { removeTrack(track); }});
    } else if (kind == Overlay::inputMenu && index >= 0) {
        const auto& row = rows_[static_cast<std::size_t>(index)];
        const auto track = target;
        const bool midi = row.kind == TrackKind::midi;
        x = 176;
        dy = 26;
        items.push_back({juce::String::fromUTF8("Padr\xc3\xa3o"), "", true, false, [this, track] {
                             backend_.tracks().setInput(track, std::nullopt);
                             refresh();
                         }});
        if (const auto devices = backend_.devices().list(); devices.ok()) {
            for (const auto& device : devices.value()) {
                if (!device.input || device.midi != midi) {
                    continue;
                }
                const auto name = device.name;
                items.push_back({juce::String::fromUTF8(name.c_str()), "", true, false, [this, track, name] {
                                     backend_.tracks().setInput(track, name);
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
                             backend_.clips().setColour(clip, std::nullopt);
                             refresh();
                         }});
        items.push_back({"Apagar clipe", "Del", true, false, [this, clip] { removeClip(clip); }});
        const int row = indexOfClipRow(clip);
        const int rowTopY = static_cast<int>(kBarH + (row < 0 ? 0.0f : rowTop(static_cast<std::size_t>(row))) - viewport_.getViewPositionY());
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
        showOverlay(std::move(menu), {x, rowTopY + dy});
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
                const float areaWidth = static_cast<float>(getWidth()) - kHeaderW;
                return static_cast<int>(kHeaderW + (paint.startBars + paint.lengthBars) / kBars * areaWidth);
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
    if (scene == Scene::groupCollapsed && group) {
        collapsedGroups_.insert(*group);
        refresh();
    }
    // estado final: alturas sem animação, para o snapshot
    anims_.clear();
    stopTimer();
    for (auto& row : rows_) {
        row.shown = row.targetH;
    }
    resized();
    repaint();
    switch (scene) {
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
