#include "ui/timeline/TrackIconArt.h"
#include "ui/session/SessionGrid.h"

#include "ui/widgets/DropOutline.h"

#include "core/Beats.h"
#include "core/GainDb.h"
#include "core/Pan.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>
#include <cmath>

namespace daw::ui {
using mixer::MixAct;
using mixer::MixHit;
using daw::LaunchState;
using session::SessionModel;
using session::SlotClip;

namespace {
// Medidas do mockup Grade.dc.html (px de design, escala 1).
constexpr float kPad = 8.0f;
constexpr float kGap = 4.0f;
constexpr float kColW = 140.0f;     // largura fixa de cada coluna de faixa: não estica com a janela
constexpr float kRightW = 148.0f;   // coluna das cenas e do master (com o recuo de 8 px)
constexpr float kRightInner = 140.0f;
constexpr float kHeadH = 78.0f;     // 8 + cabeçalho 64 + 6
constexpr float kHeadBox = 64.0f;
constexpr float kSlotH = 52.0f;
constexpr float kRowStep = 56.0f;
constexpr float kBottomH = 207.0f;
constexpr float kBoxH = 192.0f;     // caixa de canais dentro da faixa inferior
constexpr float kFaderW = 34.0f;
constexpr float kChannelH = 118.0f;
constexpr float kRadius = 3.0f;
constexpr float kHeadEmptyH = 42.0f;  // sem faixas o cabeçalho é só a caixa "Cenas"

const juce::String kDash = juce::String::fromUTF8("\xe2\x80\x94");

struct Layout {
    float contentW = 0.0f;
    float contentH = 0.0f;
    float colW = kColW;
    int tracks = 0;
    float innerX = 0.0f;   // esquerda da coluna pinada (cenas e master)
    float headY = 0.0f;    // topo pinado do cabeçalho
    float bottomY = 0.0f;  // topo pinado da faixa de canais
    float headH = kHeadH;

    float colX(int i) const { return kPad + static_cast<float>(i) * (colW + kGap); }
    float rowY(int r) const { return headH + static_cast<float>(r) * kRowStep; }
};

Layout makeLayout(int tracks, int scenes, juce::Rectangle<int> view)
{
    Layout l;
    const float vx = static_cast<float>(view.getX());
    const float vy = static_cast<float>(view.getY());
    const float vw = static_cast<float>(view.getWidth());
    const float vh = static_cast<float>(view.getHeight());
    l.tracks = tracks;
    const float tracksEnd = tracks > 0 ? kPad + static_cast<float>(tracks) * l.colW + kGap * static_cast<float>(tracks - 1) : kPad;
    l.contentW = std::max(vw, tracksEnd + kGap + kRightW + kPad);
    const float slotsH = scenes > 0 ? static_cast<float>(scenes) * kSlotH + static_cast<float>(scenes - 1) * kGap + 6.0f : 6.0f;
    l.headH = tracks > 0 ? kHeadH : kHeadEmptyH;
    l.contentH = std::max(vh, l.headH + slotsH + kBottomH);
    // como o position: sticky do mockup: recuo de 8 px sem sobra; com rolagem, encosta na direita
    l.innerX = std::min(l.contentW - kPad - kRightInner, vx + vw - kRightInner);
    l.headY = std::clamp(vy, 0.0f, std::max(0.0f, l.contentH - l.headH));
    l.bottomY = std::max(0.0f, std::min(l.contentH - kBottomH, vy + vh - kBottomH));
    return l;
}

juce::Colour clear() { return juce::Colours::transparentBlack; }

// SVG do mockup: caminhos de ícones de slot e de cena.
const char* const kPlay = "M3 1.8v12.4a.8.8 0 0 0 1.2.7l10-6.2a.8.8 0 0 0 0-1.4l-10-6.2a.8.8 0 0 0-1.2.7z";
const char* const kWait = "M4 3v10l8.5-5z";
const char* const kBars = "M2.5 6v4M6.2 3v10M9.8 5v6M13.5 2v12";
const char* const kStop = "M3 3h10v10H3z";
const char* const kDot = "M8 2.5a5.5 5.5 0 1 0 0 11 5.5 5.5 0 0 0 0-11z";
const char* const kWarn = "M8 2 14.5 13.5h-13zM8 6.5v3.2M8 11.6v0";
const char* const kImport = "M8 2v8M4.5 6.8 8 10.2l3.5-3.4M2.5 13.5h11";
const char* const kPlus = "M8 3v10M3 8h10";
const char* const kWave = "M2 8v0M5 5v6M8 2.5v11M11 5v6M14 8v0";

enum class Glyph { play, wait, bars, stop, dot, warn, import, plus, wave };

void drawGlyph(juce::Graphics& g, Glyph glyph, juce::Rectangle<float> box, juce::Colour colour)
{
    const char* path = kPlay;
    bool filled = false;
    switch (glyph) {
        case Glyph::play: path = kPlay; filled = true; break;
        case Glyph::wait: path = kWait; break;
        case Glyph::bars: path = kBars; break;
        case Glyph::stop: path = kStop; filled = true; break;
        case Glyph::dot: path = kDot; filled = true; break;
        case Glyph::warn: path = kWarn; break;
        case Glyph::import: path = kImport; break;
        case Glyph::plus: path = kPlus; break;
        case Glyph::wave: path = kWave; break;
    }
    const std::string root = filled ? std::string{"fill=\"currentColor\" stroke=\"none\""}
                                    : std::string{draw::kStroke} + draw::strokeWidth(1.8f);
    draw::drawSvg(g, box, 16.0f, 16.0f, root, std::string{"<path d=\""} + path + "\"/>", colour);
}

void drawWarning(juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
{
    drawGlyph(g, Glyph::warn, box, colour);
}

// Borda tracejada (CSS dashed): traços de 5 px com 4 de intervalo.
void drawDashedRect(juce::Graphics& g, juce::Rectangle<float> area, float width, juce::Colour colour)
{
    g.setColour(colour);
    const auto dash = [&g](float x, float y, float w, float h) { g.fillRect(x, y, w, h); };
    const float step = 9.0f;
    for (float x = area.getX(); x < area.getRight(); x += step) {
        const float w = std::min(5.0f, area.getRight() - x);
        dash(x, area.getY(), w, width);
        dash(x, area.getBottom() - width, w, width);
    }
    for (float y = area.getY(); y < area.getBottom(); y += step) {
        const float h = std::min(5.0f, area.getBottom() - y);
        dash(area.getX(), y, width, h);
        dash(area.getRight() - width, y, width, h);
    }
}

// Caixa do slot: fundo, borda de 2 px (sólida ou tracejada) e o relevo de quem está parado.
void drawSlotBox(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour bg, juce::Colour edge, bool dashed, bool relief)
{
    if (dashed) {
        g.setColour(bg);
        g.fillRoundedRectangle(r, kRadius);
        drawDashedRect(g, r.reduced(1.0f), 2.0f, edge);
    } else {
        g.setColour(edge);
        g.fillRoundedRectangle(r, kRadius);
        g.setColour(bg);
        g.fillRoundedRectangle(r.reduced(2.0f), kRadius - 1.0f);
    }
    if (relief) {
        const auto inner = r.reduced(2.0f);
        g.setColour(token("relevo-luz"));
        g.fillRect(inner.getX(), inner.getY(), inner.getWidth(), 1.0f);
        g.setColour(token("relevo-sombra"));
        g.fillRect(inner.getX(), inner.getBottom() - 3.0f, inner.getWidth(), 3.0f);
    }
}

// Faixa de canais: pan (faixas), pico, nível, visor de dB, fader e medidor. Mesmas peças do mixer, em tamanho de grade.
struct ChannelArea {
    juce::Rectangle<float> pan;    // só faixas
    juce::Rectangle<float> peak;
    juce::Rectangle<float> level;
    juce::Rectangle<float> visor;
    juce::Rectangle<float> fader;
    juce::Rectangle<float> meter;
};

ChannelArea channelArea(juce::Rectangle<float> block, bool master)
{
    ChannelArea a;
    const float meterW = master ? 22.0f : 16.0f;
    const float leftW = block.getWidth() - kFaderW - meterW - 16.0f;
    const float x = block.getX();
    const float y = block.getY();
    const float faderX = x + leftW + 8.0f;
    a.fader = {faderX, y + 8.0f, kFaderW, kChannelH - 16.0f};
    a.meter = {faderX + kFaderW + 8.0f, y + 8.0f, meterW, kChannelH - 16.0f};
    if (master) {
        a.peak = {x, y + 53.0f, leftW, 20.0f};
        a.level = {x, y + 74.0f, leftW, 16.0f};
        a.visor = {x, y + 94.0f, leftW, 24.0f};
    } else {
        a.pan = {x + 2.0f, y + 4.0f, 34.0f, 34.0f};
        a.peak = {x, y + 47.5f, leftW, 20.0f};
        a.level = {x, y + 68.5f, leftW, 16.0f};
        a.visor = {x, y + 94.0f, leftW, 24.0f};
    }
    return a;
}

// Tecla "Parar": quadrado e texto centrados.
void drawStopKey(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& label, int weight, juce::Colour fill, juce::Colour ink)
{
    draw::drawKey(g, r, fill, false, kRadius);
    const auto font = fonts::text(12.0f, weight);
    const float textW = std::ceil(font.getStringWidthFloat(label)) + 1.0f;
    const float x = r.getCentreX() - (8.6f + 8.0f + textW) / 2.0f;
    g.setColour(ink);
    g.fillRoundedRectangle(x, r.getCentreY() - 4.3f, 8.6f, 8.6f, 1.5f);
    draw::drawText(g, label, {x + 16.6f, r.getY(), textW, r.getHeight()}, font, ink, juce::Justification::centredLeft);
}

juce::String dbOf(double db)
{
    return draw::dbLabel(db);
}

}  // namespace

SessionGrid::SessionGrid(Backend& backend) : MixerSurface(backend) {}

SessionGrid::~SessionGrid()
{
    picker_.reset();
}

void SessionGrid::setModel(SessionModel model)
{
    model_ = std::move(model);
    // faixa, cena ou clipe removidos (desfazer, console) levam junto o menu e o seletor
    if (popup_ == Popup::none && picker_ == nullptr) {
        return;
    }
    const bool trackThere = std::any_of(model_.tracks.begin(), model_.tracks.end(),
                                        [this](const ChannelModel& t) { return t.id == popupTrack_; });
    const auto* clip = model_.clipAt(popupTrack_, popupScene_);
    const bool stale = !trackThere || popupScene_ >= model_.scenes || (popup_ == Popup::menu && clip == nullptr)
                       || (popup_ == Popup::midi && clip != nullptr)
                       || (picker_ != nullptr && (clip == nullptr || clip->id != pickerClip_));
    if (stale) {
        closePopups();
    }
}

bool SessionGrid::handleKey(const juce::KeyPress& key)
{
    if (!popupOpen()) {
        return false;
    }
    if (key == juce::KeyPress::escapeKey) {
        closePopups();
        return true;
    }
    if (popup_ == Popup::menu && (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)) {
        deletePopupClip();
        repaint();
        return true;
    }
    return false;
}

std::optional<Id> SessionGrid::trackAt(juce::Point<int> at) const
{
    const auto layout = makeLayout(static_cast<int>(model_.tracks.size()), model_.scenes, view_);
    const auto p = at.toFloat();
    if (p.x >= layout.innerX - kGap) {
        return std::nullopt;
    }
    for (std::size_t c = 0; c < model_.tracks.size(); ++c) {
        const float x = layout.colX(static_cast<int>(c));
        if (p.x >= x && p.x < x + layout.colW) {
            return model_.tracks[c].id;
        }
    }
    return std::nullopt;
}

void SessionGrid::setDropTrack(std::optional<Id> track)
{
    if (track != dropTrack_) {
        dropTrack_ = track;
        repaint();
    }
}

void SessionGrid::deletePopupClip()
{
    const auto* clip = model_.clipAt(popupTrack_, popupScene_);
    const auto id = clip != nullptr ? std::optional<Id>{clip->id} : std::nullopt;
    closePopups();
    if (id) {
        report(backend_.clips().remove(*id));
    }
    changed();
}

juce::Point<int> SessionGrid::contentSize(int visibleWidth, int visibleHeight) const
{
    const auto layout = makeLayout(static_cast<int>(model_.tracks.size()), model_.scenes,
                                   juce::Rectangle<int>{0, 0, visibleWidth, visibleHeight});
    return {static_cast<int>(std::ceil(layout.contentW)), static_cast<int>(std::ceil(layout.contentH))};
}

void SessionGrid::openPopup(int trackIndex, int scene, Popup popup)
{
    closePopups();
    if (trackIndex < 0 || trackIndex >= static_cast<int>(model_.tracks.size())) {
        return;
    }
    popupTrack_ = model_.tracks[static_cast<std::size_t>(trackIndex)].id;
    popupScene_ = scene;
    popup_ = popup == Popup::colour ? Popup::menu : popup;  // o seletor abre ao lado do menu
    if (popup == Popup::colour) {
        openColourPicker(popupTrack_, scene);
    }
    repaint();
}

void SessionGrid::closePopups()
{
    popup_ = Popup::none;
    closeColourPicker();
    repaint();
}

// ---------- ações ----------

void SessionGrid::clickSlot(Id track, int scene, bool popupTrigger)
{
    const auto* clip = model_.clipAt(track, scene);
    const auto state = model_.launchAt(track, scene);
    closePopups();
    if (popupTrigger) {
        if (clip != nullptr) {
            popup_ = Popup::menu;
            popupTrack_ = track;
            popupScene_ = scene;
        }
        return;
    }
    if (clip == nullptr) {
        const auto found = std::find_if(model_.tracks.begin(), model_.tracks.end(),
                                        [track](const ChannelModel& channel) { return channel.id == track; });
        if (found == model_.tracks.end() || found->armed) {
            return;  // "gravar neste slot" (mockup): o motor ainda não grava num slot escolhido
        }
        if (found->midi) {
            popup_ = Popup::midi;
            popupTrack_ = track;
            popupScene_ = scene;
        } else {
            importInto(track, scene);
        }
        return;
    }
    if (state) {
        report(backend_.session().stopTrack(track));
    } else {
        report(backend_.session().launchClip(track, scene));
    }
}

void SessionGrid::importInto(Id track, int scene)
{
    chooser_ = std::make_unique<juce::FileChooser>(juce::String::fromUTF8("Importar \xc3\xa1udio"), juce::File{},
                                                   "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, track, scene](const juce::FileChooser& chosen) {
                              const auto file = chosen.getResult();
                              if (file == juce::File{}) {
                                  return;
                              }
                              const auto utf8 = file.getFullPathName().toStdString();
                              const std::filesystem::path path{std::u8string{utf8.begin(), utf8.end()}};
                              report(backend_.session().ensureScenes(scene + 1));
                              const auto imported = backend_.session().importAudio(track, scene, path);
                              if (!imported.ok()) {
                                  report(Error{imported.error().message});
                              }
                              changed();
                          });
}

void SessionGrid::openColourPicker(Id track, int scene)
{
    const auto* clip = model_.clipAt(track, scene);
    if (clip == nullptr) {
        return;
    }
    closeColourPicker();
    const Id clipId = clip->id;
    pickerClip_ = clipId;
    popupTrack_ = track;
    popupScene_ = scene;
    std::optional<juce::Colour> current;
    if (clip->colour) {
        current = draw::hexColour(clip->colour->hex());
    }
    picker_ = std::make_unique<ColourPicker>(
        juce::String::fromUTF8("Cor de ") + clip->name, current, true, [this, clipId](std::optional<juce::Colour> colour) {
            std::optional<Colour> value;
            if (colour) {
                value = Colour::from(draw::hexOf(*colour));
            }
            report(backend_.clips().setColour(clipId, value));
            changed();
        });
    picker_->onDone = [this] {
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<SessionGrid>{this}] {
            if (safe != nullptr) {
                safe->closePopups();
            }
        });
    };
    // ao lado do slot (à esquerda se não couber), sempre dentro do conteúdo
    const auto layout = makeLayout(static_cast<int>(model_.tracks.size()), model_.scenes, view_);
    const auto column = std::find_if(model_.tracks.begin(), model_.tracks.end(), [track](const ChannelModel& t) { return t.id == track; });
    const float cellX = layout.colX(static_cast<int>(column - model_.tracks.begin()));
    const float cellY = layout.rowY(scene);
    const float rightX = cellX + std::max(layout.colW, 22.0f + 216.0f) + 8.0f;  // ao lado do menu do clipe
    const float x = rightX + picker_->getWidth() <= layout.contentW ? rightX : cellX - picker_->getWidth() - 8.0f;
    const float y = std::clamp(cellY, 0.0f, std::max(0.0f, layout.contentH - static_cast<float>(picker_->getHeight())));
    picker_->setTopLeftPosition(static_cast<int>(std::max(0.0f, x)), static_cast<int>(y));
    addAndMakeVisible(*picker_);
    picker_->toFront(false);
}

void SessionGrid::closeColourPicker()
{
    if (picker_ != nullptr) {
        removeChildComponent(picker_.get());
        juce::MessageManager::callAsync([raw = picker_.release()] { delete raw; });
    }
}

const SessionGrid::Action* SessionGrid::actionAt(juce::Point<float> at) const
{
    for (auto it = actions_.rbegin(); it != actions_.rend(); ++it) {
        if (it->area.contains(at)) {
            return &*it;
        }
    }
    return nullptr;
}

void SessionGrid::mouseDown(const juce::MouseEvent& e)
{
    if (const auto* action = actionAt(e.position)) {
        const Action hit = *action;
        if (hit.act != Act::swallow && hit.act != Act::menuColour && picker_ != nullptr) {
            closeColourPicker();
        }
        switch (hit.act) {
            case Act::slot: clickSlot(hit.track, hit.scene, e.mods.isPopupMenu()); break;
            case Act::sceneLaunch: report(backend_.session().launchScene(hit.scene)); break;
            case Act::stopTrack: report(backend_.session().stopTrack(hit.track)); break;
            case Act::stopAll: report(backend_.session().stopAll()); break;
            case Act::midiDuration:
                midiBeats_ = midiBeats_ == 32 ? 4 : midiBeats_ * 2;
                break;
            case Act::midiCreate: {
                report(backend_.session().ensureScenes(popupScene_ + 1));
                const auto created = backend_.session().addMidiClip(popupTrack_, popupScene_, Beats{static_cast<double>(midiBeats_)});
                if (!created.ok()) {
                    report(Error{created.error().message});
                }
                popup_ = Popup::none;
                changed();
                break;
            }
            case Act::midiCancel: popup_ = Popup::none; break;
            case Act::menuColour: openColourPicker(popupTrack_, popupScene_); break;
            case Act::menuBack: {
                const auto* clip = model_.clipAt(popupTrack_, popupScene_);
                popup_ = Popup::none;
                if (clip != nullptr) {
                    report(backend_.clips().setColour(clip->id, std::nullopt));
                }
                changed();
                break;
            }
            case Act::menuDelete: deletePopupClip(); break;
            case Act::swallow: return;
        }
        repaint();
        return;
    }
    if (popupOpen()) {
        closePopups();
    }
    MixerSurface::mouseDown(e);
}

void SessionGrid::onClick(const MixHit& hit)
{
    if (hit.act == MixAct::peak) {
        resetPeaks(hit.row);
        return;
    }
    const bool on = hit.value != 0.0;
    switch (hit.act) {
        case MixAct::mute: report(backend_.mixer().setMute(hit.row, !on)); break;
        case MixAct::solo: report(backend_.mixer().setSolo(hit.row, !on)); break;
        case MixAct::arm: report(backend_.tracks().arm(hit.row, !on)); break;
        default: break;
    }
}

bool SessionGrid::setGain(const MixHit& hit, double db, bool continuing)
{
    const auto gain = GainDb::from(db);
    if (!gain) {
        return false;
    }
    const bool master = hit.row == model_.master.id;
    const auto status = master ? backend_.mixer().setMasterGain(*gain, continuing) : backend_.mixer().setGain(hit.row, *gain, continuing);
    report(status);
    return status.ok();
}

bool SessionGrid::setPan(const MixHit& hit, double pan, bool continuing)
{
    const auto value = Pan::from(pan);
    if (!value) {
        return false;
    }
    const auto status = backend_.mixer().setPan(hit.row, *value, continuing);
    report(status);
    return status.ok();
}

// ---------- pintura ----------

void SessionGrid::paint(juce::Graphics& g)
{
    actions_.clear();
    hits_.clear();
    const auto layout = makeLayout(static_cast<int>(model_.tracks.size()), model_.scenes, view_);
    const auto fundo = token("fundo");
    g.fillAll(fundo);
    const int scenes = model_.scenes;
    const auto& tracks = model_.tracks;
    const bool empty = tracks.empty();
    // o que fica sob o cabeçalho, a faixa de canais ou a coluna da direita (pinados) não recebe clique
    const float right = layout.innerX - kGap;
    const auto seen = [right](juce::Rectangle<float> r, float top, float bottom) {
        return r.getIntersection({0.0f, top, right, std::max(0.0f, bottom - top)});
    };
    const auto addHit = [this, &seen](juce::Rectangle<float> r, MixAct act, Id row, double value) {
        if (const auto area = seen(r, r.getY(), r.getBottom()); !area.isEmpty()) {
            hits_.push_back({area, act, row, value});
        }
    };
    const float bodyTop = layout.headY + layout.headH;
    // só se desenha o que aparece: cada ícone de slot custa um SVG, e a grade repinta a 10 Hz
    const auto shown = view_.isEmpty() ? getLocalBounds().toFloat() : view_.toFloat();
    const auto offX = [&shown, &layout](float x) { return x > shown.getRight() || x + layout.colW < shown.getX(); };
    const auto offY = [&shown](float y) { return y > shown.getBottom() || y + kSlotH < shown.getY(); };

    // slots (corpo, rolável)
    for (std::size_t c = 0; c < tracks.size(); ++c) {
        const auto& track = tracks[c];
        const float x = layout.colX(static_cast<int>(c));
        for (int r = 0; r < scenes; ++r) {
            if (offX(x) || offY(layout.rowY(r))) {
                continue;
            }
            const juce::Rectangle<float> cell{x, layout.rowY(r), layout.colW, kSlotH};
            const auto* clip = model_.clipAt(track.id, r);
            const auto state = model_.launchAt(track.id, r);
            const bool midi = track.midi;
            juce::Colour bg = token("superficie");
            juce::Colour edge = token("borda-fina");
            juce::Colour ink = token("texto-apoio");
            juce::Colour btnBg = clear();
            juce::Colour btnInk = token("texto-apoio");
            juce::String name;
            juce::String sub;
            bool dashed = false;
            bool relief = false;
            bool bold = false;
            Glyph glyph = midi ? Glyph::plus : Glyph::import;
            if (clip == nullptr) {
                if (track.armed) {
                    glyph = Glyph::dot;  // gravar neste slot
                }
                if (popup_ == Popup::midi && popupTrack_ == track.id && popupScene_ == r) {
                    name = "Criar clipe";
                    edge = token("texto-apoio");
                }
            } else if (!state) {
                bg = token("controle");
                edge = token("controle");
                ink = token("texto");
                btnBg = clip->tint.bg;
                btnInk = clip->tint.ink;
                glyph = Glyph::play;
                name = clip->name;
                relief = true;
                bold = true;
            } else if (*state == LaunchState::queued) {
                bg = token("fundo");
                edge = clip->tint.fio;
                dashed = true;
                ink = token("texto");
                btnInk = token("texto");
                glyph = Glyph::wait;
                name = clip->name;
                sub = "Na fila";
                bold = true;
            } else if (*state == LaunchState::playing) {
                bg = clip->tint.bg;
                edge = clip->tint.fio;
                ink = clip->tint.ink;
                btnBg = clip->tint.ink;
                btnInk = clip->tint.bg;
                glyph = Glyph::bars;
                name = clip->name;
                sub = "Tocando";
                bold = true;
            } else {
                bg = clip->tint.bg;
                edge = fundo;
                dashed = true;
                ink = clip->tint.ink;
                btnBg = clip->tint.ink;
                btnInk = clip->tint.bg;
                glyph = Glyph::stop;
                name = clip->name;
                sub = "Parando";
                bold = true;
            }
            if (popup_ == Popup::menu && popupTrack_ == track.id && popupScene_ == r && !state) {
                edge = token("texto-apoio");
            }
            drawSlotBox(g, cell, bg, edge, dashed, relief);
            const auto inner = cell.reduced(2.0f);
            if (!btnBg.isTransparent()) {
                g.setColour(btnBg);
                g.fillRect(inner.getX(), inner.getY(), 34.0f, inner.getHeight());
            }
            drawGlyph(g, glyph, {inner.getX() + 9.5f, inner.getCentreY() - 7.5f, 15.0f, 15.0f}, btnInk);
            const float tx = inner.getX() + 34.0f + 9.0f;
            const float tw = inner.getRight() - tx - 6.0f;
            if (!name.isEmpty()) {
                const auto font = fonts::text(12.0f, bold ? 600 : 500);
                const float nameY = sub.isEmpty() ? inner.getCentreY() - 7.2f : inner.getCentreY() - 15.3f;
                draw::drawText(g, name, {tx, nameY, tw, 14.4f}, font, ink, juce::Justification::centredLeft);
                if (clip != nullptr && clip->ownColour) {
                    const float dropX = tx + std::min(tw - 9.0f, font.getStringWidthFloat(name) + 6.0f);
                    draw::drawSvg(g, {dropX, inner.getCentreY() - 6.0f, 9.0f, 11.0f}, 9.0f, 11.0f, "fill=\"currentColor\" stroke=\"none\"",
                                  "<path d=\"M4.5 0C6.5 3 8.5 5 8.5 7a4 4 0 0 1-8 0c0-2 2-4 4-7z\"/>", ink);
                }
            }
            if (!sub.isEmpty()) {
                draw::drawText(g, sub, {tx, inner.getCentreY() + 2.3f, tw, 13.2f}, fonts::text(11.0f, 600), ink,
                               juce::Justification::centredLeft);
            }
            if (const auto area = seen(cell, bodyTop, layout.bottomY); !area.isEmpty()) {
                actions_.push_back({area, Act::slot, track.id, r});
            }
        }
    }

    // fundo da coluna pinada: os slots rolados passam por baixo
    g.setColour(fundo);
    g.fillRect(right - kGap, 0.0f, layout.contentW - right + kGap, layout.contentH);

    // cenas (pinadas à direita, abaixo do cabeçalho)
    for (int r = 0; r < scenes; ++r) {
        if (offY(layout.rowY(r))) {
            continue;
        }
        const juce::Rectangle<float> button{layout.innerX, layout.rowY(r), kRightInner, kSlotH};
        const bool playing = model_.anyLaunchInScene(r);
        const auto bg = empty ? token("superficie") : playing ? token("ligado") : token("controle");
        const auto fg = empty ? token("texto-desabilitado") : playing ? token("ligado-texto") : token("texto");
        draw::drawKey(g, button, bg, false, kRadius);
        drawGlyph(g, Glyph::play, {button.getX() + 12.0f, button.getCentreY() - 6.0f, 12.0f, 12.0f}, fg);
        const auto sceneFont = fonts::text(13.0f, 600);
        const float labelW = std::ceil(sceneFont.getStringWidthFloat("Cena")) + 1.0f;
        draw::drawText(g, "Cena", {button.getX() + 34.0f, button.getY(), labelW, kSlotH}, sceneFont, fg,
                       juce::Justification::centredLeft);
        draw::drawText(g, juce::String(r), {button.getX() + 34.0f + labelW + 10.0f, button.getY(), 40.0f, kSlotH},
                       fonts::number(19.0f, 500), fg, juce::Justification::centredLeft);
        const auto clickable = button.getIntersection({0.0f, bodyTop, layout.contentW, std::max(0.0f, layout.bottomY - bodyTop)});
        if (!empty && r < model_.engineScenes && !clickable.isEmpty()) {
            actions_.push_back({clickable, Act::sceneLaunch, 0, r});
        }
    }

    // cabeçalho das faixas (pinado no topo) e a coluna "Cenas"
    const float headY = layout.headY;
    g.setColour(fundo);
    g.fillRect(0.0f, headY, layout.contentW, layout.headH);
    for (std::size_t c = 0; c < tracks.size(); ++c) {
        const auto& track = tracks[c];
        const float x = layout.colX(static_cast<int>(c));
        const float w = layout.colW;
        if (offX(x)) {
            continue;
        }
        juce::Rectangle<float> box{x, headY + 8.0f, w, kHeadBox};
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(box, 4.0f);
        const auto bar = box.removeFromTop(28.0f);
        const auto barBg = track.muted ? token("faixa-muda") : track.tint.bg;
        const auto barInk = track.muted ? token("texto-inverso") : track.tint.ink;
        g.setColour(barBg);
        g.fillRoundedRectangle(bar, 4.0f);
        g.setColour(track.muted ? barBg : track.tint.fio);
        g.drawRoundedRectangle(bar.reduced(0.5f), 4.0f, 1.0f);
        draw::drawText(g, juce::String(track.number), {bar.getX() + 9.0f, bar.getY(), 16.0f, bar.getHeight()}, fonts::text(13.0f, 700),
                       barInk, juce::Justification::centredLeft);
        const float nameX = bar.getX() + (track.icon ? 47.0f : 26.0f);
        if (track.icon) {
            // ícone de 17 px entre o número e o nome (design IcoSession)
            draw::drawSvg(g, {bar.getX() + 26.0f, bar.getCentreY() - 8.5f, 17.0f, 17.0f}, 24.0f, 24.0f,
                          draw::kStroke + draw::strokeWidth(1.6f), std::string{daw::ui::trackIconBody(*track.icon)}, barInk);
        }
        draw::drawText(g, track.name, {nameX, bar.getY(), bar.getRight() - 46.0f - nameX, bar.getHeight()},
                       fonts::text(13.0f, 700), barInk, juce::Justification::centredLeft);
        draw::drawText(g, track.midi ? "MIDI" : juce::String::fromUTF8("\xc3\x81udio"),
                       {bar.getRight() - 46.0f, bar.getY(), 37.0f, bar.getHeight()}, fonts::text(11.0f, 600), barInk,
                       juce::Justification::centredRight);
        // M, S e R
        const float bw = (w - 20.0f) / 3.0f;
        const float by = box.getY() + 6.0f;
        const juce::Rectangle<float> mute{x + 6.0f, by, bw, 24.0f};
        const juce::Rectangle<float> solo{mute.getRight() + 4.0f, by, bw, 24.0f};
        const juce::Rectangle<float> arm{solo.getRight() + 4.0f, by, bw, 24.0f};
        draw::drawKey(g, mute, track.muted ? token("mute") : token("controle"), track.muted, 2.0f);
        draw::drawText(g, "M", mute, fonts::text(12.0f, 700), track.muted ? token("mute-texto") : token("texto"), juce::Justification::centred);
        draw::drawKey(g, solo, track.solo ? token("solo") : token("controle"), track.solo, 2.0f);
        draw::drawText(g, "S", solo, fonts::text(12.0f, 700), track.solo ? token("solo-texto") : token("texto"), juce::Justification::centred);
        mixer::drawArm(g, arm, track.armed, track.canArm);
        addHit(mute, MixAct::mute, track.id, track.muted ? 1.0 : 0.0);
        addHit(solo, MixAct::solo, track.id, track.solo ? 1.0 : 0.0);
        if (track.canArm) {
            addHit(arm, MixAct::arm, track.id, track.armed ? 1.0 : 0.0);
        }
    }
    g.setColour(fundo);
    g.fillRect(right, headY, layout.contentW - right, layout.headH);
    g.setColour(token("texto"));
    g.fillRoundedRectangle({layout.innerX, headY + 8.0f, kRightInner, 28.0f}, 4.0f);
    draw::drawText(g, "Cenas", {layout.innerX + 10.0f, headY + 8.0f, kRightInner - 20.0f, 28.0f}, fonts::text(13.0f, 700),
                   token("texto-inverso"), juce::Justification::centredLeft);

    // faixa de canais (pinada embaixo)
    const float bottomY = layout.bottomY;
    g.setColour(fundo);
    g.fillRect(0.0f, bottomY, layout.contentW, kBottomH);
    g.setColour(token("borda"));
    g.fillRect(0.0f, bottomY, layout.contentW, 1.0f);
    for (std::size_t c = 0; c < tracks.size(); ++c) {
        const auto& track = tracks[c];
        const float x = layout.colX(static_cast<int>(c));
        const float w = layout.colW;
        if (offX(x)) {
            continue;
        }
        const juce::Rectangle<float> box{x, bottomY + 7.0f, w, kBoxH};
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(box, 4.0f);
        const auto scene = model_.sceneOf(track.id);
        const bool muda = model_.timelineMuted(track.id);
        const bool inSession = scene.has_value() && model_.inSession.count(track.id) > 0;
        const juce::Rectangle<float> label{x + 6.0f, bottomY + 13.0f, w - 12.0f, 22.0f};
        g.setColour(token(muda ? "aviso-fundo" : "superficie"));
        g.fillRoundedRectangle(label, 2.0f);
        auto text = label.reduced(7.0f, 0.0f);
        if (muda) {
            drawWarning(g, text.removeFromLeft(14.0f).withSizeKeepingCentre(14.0f, 14.0f), token("aviso"));
            text.removeFromLeft(6.0f);
        }
        const auto status = muda ? juce::String{"Timeline muda"}
                                 : inSession ? "Session, cena " + juce::String(*scene) : juce::String{"Timeline"};
        draw::drawText(g, status, text, fonts::text(11.0f, 600), token(muda ? "aviso" : "texto-apoio"), juce::Justification::centredLeft);
        const juce::Rectangle<float> stop{x + 6.0f, bottomY + 41.0f, w - 12.0f, 28.0f};
        drawStopKey(g, stop, "Parar faixa", 600, inSession ? token("controle") : token("superficie"),
                    inSession ? token("texto") : token("texto-desabilitado"));
        if (const auto area = seen(stop, stop.getY(), stop.getBottom()); inSession && !area.isEmpty()) {
            actions_.push_back({area, Act::stopTrack, track.id, -1});
        }
        const juce::Rectangle<float> block{x + 6.0f, bottomY + 75.0f, w - 12.0f, kChannelH};
        const auto area = channelArea(block, false);
        const auto arc = track.muted ? token("faixa-muda") : track.tint.fio;
        mixer::drawPanKnob(g, area.pan, track.pan, arc);
        draw::drawText(g, "Pan", {area.pan.getRight() + 8.0f, area.pan.getY(), 60.0f, 13.0f}, fonts::text(11.0f, 400),
                       token("texto-apoio"), juce::Justification::centredLeft);
        draw::drawText(g, mixer::panLabel(track.pan), {area.pan.getRight() + 8.0f, area.pan.getY() + 14.0f, 80.0f, 19.0f},
                       fonts::number(16.0f, 500), token("texto"), juce::Justification::centredLeft);
        addHit(area.pan, MixAct::pan, track.id, track.pan);
        mixer::drawPeak(g, area.peak, track.peakDb);
        addHit(area.peak, MixAct::peak, track.id, 0.0);
        mixer::drawLevel(g, area.level, track.levelDb);
        mixer::drawVisor(g, area.visor, dbOf(track.gainDb));
        mixer::drawFader(g, area.fader, track.gainDb, kFaderW, true);
        addHit(area.fader, MixAct::fader, track.id, track.gainDb);
        mixer::drawMeterPair(g, area.meter, 7.0f, track.levelDb, track.peakDb, 5.0f);
    }

    // master (pinado à direita, embaixo)
    g.setColour(fundo);
    g.fillRect(right, bottomY + 1.0f, layout.contentW - right, kBottomH - 1.0f);
    const juce::Rectangle<float> masterBox{layout.innerX, bottomY + 7.0f, kRightInner, kBoxH};
    g.setColour(token("controle"));
    g.fillRoundedRectangle(masterBox, 4.0f);
    draw::drawText(g, "Master", {masterBox.getX() + 6.0f, bottomY + 13.0f, 80.0f, 22.0f}, fonts::text(12.0f, 700), token("texto"),
                   juce::Justification::centredLeft);
    const juce::Rectangle<float> stopAll{masterBox.getX() + 6.0f, bottomY + 41.0f, kRightInner - 12.0f, 28.0f};
    drawStopKey(g, stopAll, "Parar tudo", 700, token(empty ? "superficie-2" : "controle-ativo"),
                token(empty ? "texto-desabilitado" : "texto"));
    if (!empty) {
        actions_.push_back({stopAll, Act::stopAll, 0, -1});
    }
    const juce::Rectangle<float> masterBlock{masterBox.getX() + 6.0f, bottomY + 75.0f, kRightInner - 12.0f, kChannelH};
    const auto master = channelArea(masterBlock, true);
    const bool clipping = model_.master.peakDb && *model_.master.peakDb > 0.0;
    g.setColour(token(clipping ? "gravacao" : "visor"));
    g.fillRoundedRectangle(master.peak, 1.0f);
    draw::drawText(g, model_.master.peakDb ? dbOf(*model_.master.peakDb) : kDash, master.peak, fonts::number(15.0f, 500),
                   token(clipping ? "gravacao-texto" : "visor-texto"), juce::Justification::centred);
    hits_.push_back({master.peak, MixAct::peak, model_.master.id, 0.0});
    draw::drawText(g, model_.master.levelDb ? dbOf(*model_.master.levelDb) : kDash, master.level, fonts::number(15.0f, 500),
                   token("texto-apoio"), juce::Justification::centred);
    mixer::drawVisor(g, master.visor, dbOf(model_.master.gainDb));
    mixer::drawFader(g, master.fader, model_.master.gainDb, kFaderW, true);
    hits_.push_back({master.fader, MixAct::fader, model_.master.id, model_.master.gainDb});
    mixer::drawMeterPair(g, master.meter, 10.0f, model_.master.levelDb, model_.master.peakDb, 5.0f);

    // menus de slot e o de clipe nova (por cima de tudo)
    if (popup_ == Popup::midi || popup_ == Popup::menu) {
        const auto idx = std::find_if(tracks.begin(), tracks.end(), [this](const ChannelModel& t) { return t.id == popupTrack_; });
        if (idx != tracks.end() && popupScene_ >= 0 && popupScene_ < scenes) {
            const auto column = static_cast<int>(idx - tracks.begin());
            const juce::Rectangle<float> cell{layout.colX(column), layout.rowY(popupScene_), layout.colW, kSlotH};
            if (popup_ == Popup::midi) {
                const juce::Rectangle<float> card{cell.getX() + 8.0f, cell.getY() + 48.0f, 236.0f, 134.0f};
                g.setColour(token("controle-ativo"));
                g.fillRoundedRectangle(card, 5.0f);
                g.setColour(token("superficie-2"));
                g.fillRoundedRectangle(card.reduced(1.0f), 4.0f);
                actions_.push_back({card, Act::swallow, 0, -1});  // antes dos botões: o clique procura do fim para o começo
                draw::drawText(g, "Novo clipe MIDI", {card.getX() + 14.0f, card.getY() + 14.0f, 200.0f, 18.0f}, fonts::text(14.0f, 600),
                               token("texto"), juce::Justification::centredLeft);
                draw::drawText(g, juce::String::fromUTF8("Dura\xc3\xa7\xc3\xa3o em tempos"), {card.getX() + 14.0f, card.getY() + 46.0f, 130.0f, 32.0f},
                               fonts::text(13.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
                const juce::Rectangle<float> duration{card.getRight() - 78.0f, card.getY() + 44.0f, 64.0f, 32.0f};
                g.setColour(token("visor"));
                g.fillRoundedRectangle(duration, 2.0f);
                g.setColour(token("texto"));
                g.drawRoundedRectangle(duration.reduced(1.0f), 2.0f, 2.0f);
                draw::drawText(g, juce::String(midiBeats_), duration, fonts::number(18.0f, 500), token("visor-texto"),
                               juce::Justification::centred);
                actions_.push_back({duration, Act::midiDuration, popupTrack_, popupScene_});
                const juce::Rectangle<float> cancel{card.getX() + 14.0f, card.getBottom() - 46.0f, (card.getWidth() - 34.0f) / 2.0f, 32.0f};
                const juce::Rectangle<float> create{cancel.getRight() + 6.0f, cancel.getY(), cancel.getWidth(), 32.0f};
                draw::drawKey(g, cancel, token("controle"), false, 3.0f);
                draw::drawText(g, "Cancelar", cancel, fonts::text(13.0f, 600), token("texto"), juce::Justification::centred);
                draw::drawKey(g, create, token("destaque"), false, 3.0f);
                draw::drawText(g, "Criar", create, fonts::text(13.0f, 600), token("destaque-texto"), juce::Justification::centred);
                actions_.push_back({cancel, Act::midiCancel, popupTrack_, popupScene_});
                actions_.push_back({create, Act::midiCreate, popupTrack_, popupScene_});
            } else {
                struct Row {
                    juce::String label;
                    const char* key;
                    std::optional<Act> act;
                };
                const auto* clip = model_.clipAt(popupTrack_, popupScene_);
                std::vector<Row> rows{{"Abrir no piano roll", "", std::nullopt}, {"Cor", ">", Act::menuColour}};
                if (clip != nullptr && clip->ownColour) {
                    rows.push_back({juce::String::fromUTF8("Voltar \xc3\xa0 cor da faixa"), "", Act::menuBack});
                }
                rows.push_back({"Apagar clipe", "Del", Act::menuDelete});
                const juce::Rectangle<float> card{cell.getX() + 22.0f, cell.getY() + 44.0f, 216.0f,
                                                  10.0f + 34.0f * static_cast<float>(rows.size())};
                g.setColour(token("controle-ativo"));
                g.fillRoundedRectangle(card, 5.0f);
                g.setColour(token("superficie-2"));
                g.fillRoundedRectangle(card.reduced(1.0f), 4.0f);
                actions_.push_back({card, Act::swallow, 0, -1});
                for (std::size_t n = 0; n < rows.size(); ++n) {
                    const juce::Rectangle<float> line{card.getX() + 6.0f, card.getY() + 6.0f + static_cast<float>(n) * 34.0f,
                                                      card.getWidth() - 12.0f, 32.0f};
                    const bool enabled = rows[n].act.has_value();
                    if (rows[n].act == Act::menuColour) {
                        draw::drawKey(g, line, token("controle-ativo"), false, 3.0f);
                    }
                    draw::drawText(g, rows[n].label, line.withTrimmedLeft(10.0f), fonts::text(13.0f, 500),
                                   enabled ? token("texto") : token("texto-desabilitado"), juce::Justification::centredLeft);
                    draw::drawText(g, rows[n].key, line.withTrimmedRight(10.0f), fonts::number(16.0f, 500), token("texto-apoio"),
                                   juce::Justification::centredRight);
                    if (enabled) {
                        actions_.push_back({line, *rows[n].act, popupTrack_, popupScene_});
                    }
                }
            }
        }
    }

    // contorno de quem recebe o timbre arrastado: a coluna visível inteira
    for (std::size_t c = 0; dropTrack_ && c < tracks.size(); ++c) {
        if (tracks[c].id == *dropTrack_) {
            paintDropOutline(g, {layout.colX(static_cast<int>(c)), shown.getY(), layout.colW, shown.getHeight()});
        }
    }
}

}  // namespace daw::ui
