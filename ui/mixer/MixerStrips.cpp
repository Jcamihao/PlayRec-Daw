#include "ui/mixer/MixerStrips.h"
#include "ui/options/InputNames.h"
#include "ui/options/Behaviour.h"

#include "core/GainDb.h"
#include "core/Pan.h"
#include "engine/Backend.h"
#include "ui/mixer/MixerScale.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TrackIconArt.h"
#include "ui/widgets/DropOutline.h"

#include <algorithm>

namespace daw::ui::mixer {
using draw::drawText;

namespace {
constexpr float kRowH = 20.0f;
constexpr float kRowGap = 3.0f;

// Linhas de efeito do canal: instrumento (faixa MIDI), efeitos nativos e plugins, nesta ordem.
int chainLength(const ChannelModel& ch)
{
    return static_cast<int>(ch.effects.size() + ch.plugins.size()) + (ch.instrument.isNotEmpty() ? 1 : 0);
}
}  // namespace

MixerStrips::MixerStrips(Backend& backend) : MixerSurface(backend) {}

void MixerStrips::setChannels(std::vector<ChannelModel> channels)
{
    channels_ = std::move(channels);
    repaint();
}

void MixerStrips::setLevels(const std::vector<LevelInfo>& levels)
{
    bool changed = false;
    for (auto& channel : channels_) {
        for (const auto& level : levels) {
            if (level.track == channel.id && channel.levelDb
                && (*channel.levelDb != level.level.value() || channel.peakDb != level.peak.value())) {
                channel.levelDb = level.level.value();
                channel.peakDb = level.peak.value();
                changed = true;
            }
        }
    }
    if (changed) {
        repaint();
    }
}

int MixerStrips::longestChain() const
{
    int longest = 0;
    for (const auto& channel : channels_) {
        longest = std::max(longest, chainLength(channel));
    }
    return longest;
}

void MixerStrips::setGeometry(float stripW, bool tall)
{
    stripW_ = stripW;
    tall_ = tall;
    repaint();
}

void MixerStrips::paint(juce::Graphics& g)
{
    hits_.clear();
    if (tall_) {
        paintTall(g);
        paintEffectDrag(g);
        paintDrop(g);
        return;
    }
    const auto area = getLocalBounds().toFloat();
    if (channels_.empty()) {
        g.setColour(token("fundo"));
        g.fillRoundedRectangle(area, 4.0f);
        drawText(g, juce::String::fromUTF8("As faixas aparecem aqui quando você criar a primeira."), area,
                 fonts::text(13.0f), token("texto-apoio"), juce::Justification::centred);
        return;
    }
    for (std::size_t i = 0; i < channels_.size(); ++i) {
        paintStrip(g, stripArea(i), channels_[i]);
    }
    paintEffectDrag(g);
    paintDrop(g);
}

juce::Rectangle<float> MixerStrips::stripArea(std::size_t index) const
{
    const float step = stripW_ + (tall_ ? 0.0f : kStripGap);
    return {static_cast<float>(index) * step, 0.0f, stripW_, static_cast<float>(getHeight())};
}

std::optional<Id> MixerStrips::trackAt(juce::Point<int> at) const
{
    for (std::size_t i = 0; i < channels_.size(); ++i) {
        if (!channels_[i].group && stripArea(i).contains(at.toFloat())) {
            return channels_[i].id;
        }
    }
    return std::nullopt;
}

void MixerStrips::setDropTrack(std::optional<Id> track)
{
    if (track != dropTrack_) {
        dropTrack_ = track;
        repaint();
    }
}

void MixerStrips::paintDrop(juce::Graphics& g) const
{
    for (std::size_t i = 0; dropTrack_ && i < channels_.size(); ++i) {
        if (channels_[i].id == *dropTrack_) {
            paintDropOutline(g, stripArea(i));
        }
    }
}

// Canal do painel de baixo (mockup Mixer): nome, efeitos, monitor e, lado a lado, controles e medidor.
void MixerStrips::paintStrip(juce::Graphics& g, juce::Rectangle<float> area, const ChannelModel& ch)
{
    juce::Path path;
    path.addRoundedRectangle(area, 4.0f);
    g.setColour(token("superficie-2"));
    g.fillPath(path);
    g.saveState();
    g.reduceClipRegion(path);

    auto body = area;
    const auto head = body.removeFromTop(kHeaderH);
    const auto ink = ch.muted ? token("texto-inverso") : juce::Colour{ch.tint.ink};
    g.setColour(ch.muted ? token("faixa-muda") : ch.tint.bg);
    g.fillRect(head);
    g.setColour(ch.muted ? token("faixa-muda") : ch.tint.fio);
    g.drawRect(head, 1.0f);
    auto title = head.withTrimmedLeft(7.0f).withTrimmedRight(5.0f);
    const auto titleFont = fonts::text(12.0f, 700);
    if (!ch.group) {
        const juce::String number{ch.number};
        drawText(g, number, title.removeFromLeft(titleFont.getStringWidthFloat(number) + 1.0f), titleFont, ink,
                 juce::Justification::centredLeft);
        title.removeFromLeft(5.0f);
    }
    if (ch.group || ch.icon) {
        const auto icon = title.removeFromLeft(17.0f).withSizeKeepingCentre(17.0f, 17.0f);
        draw::drawSvg(g, icon, 24.0f, 24.0f, draw::kStroke + draw::strokeWidth(2.0f),
                      ch.group ? std::string{"<path d=\"M3 5h6l2 2.5h10V19H3z\"/>"} : std::string{daw::ui::trackIconBody(*ch.icon)},
                      ink);
        title.removeFromLeft(5.0f);
    }
    drawText(g, ch.name, title, titleFont, ink, juce::Justification::centredLeft);
    hits_.reserve(hits_.size() + 16);

    body = body.reduced(5.0f);
    paintRows(g, body, ch);
    body.removeFromTop(4.0f);
    const auto monitor = body.removeFromTop(20.0f);
    if (!ch.group) {
        drawMonitor(g, monitor, ch.monitor, ch.id, ch.midi || ch.hasInput, false, hits_);
    }
    body.removeFromTop(4.0f);

    // direita: medidor (2 x 7 px) e régua com o triângulo; esquerda: pico, volume, pan e botões
    auto scale = body.removeFromRight(29.0f);
    body.removeFromRight(3.0f);
    const auto meter = body.removeFromRight(15.0f);
    body.removeFromRight(4.0f);
    drawRulerMeter(g, meter, 7.0f, ch.levelDb, ch.peakDb);
    drawRulerFader(g, scale, ch.gainDb, ch.id, hits_);

    const auto peak = body.removeFromTop(20.0f);
    drawPeakValue(g, peak, ch.peakDb, 99.0f);
    hits_.push_back({peak, MixAct::peak, ch.id, 0.0});
    body.removeFromTop(3.0f);
    drawVolume(g, body.removeFromTop(20.0f), ch.gainDb, 15.0f, true);

    const bool silent = ch.muted;
    if (!ch.group) {
        const auto arm = body.removeFromBottom(19.0f);
        drawArm(g, arm, ch.armed, ch.canArm);
        if (ch.canArm) {
            hits_.push_back({arm, MixAct::arm, ch.id, 0.0});
        }
    } else {
        body.removeFromBottom(19.0f);
    }
    body.removeFromBottom(3.0f);
    const auto solo = body.removeFromBottom(19.0f);
    drawKeyButton(g, solo, "S", 11.0f, ch.solo ? "solo" : "controle", ch.solo, ch.solo ? "solo-texto" : "texto");
    hits_.push_back({solo, MixAct::solo, ch.id, 0.0});
    body.removeFromBottom(3.0f);
    // o botão do número liga e desliga o som (mudo)
    const auto number = body.removeFromBottom(26.0f);
    draw::drawKey(g, number, token(silent ? "controle" : "ligado"), !silent, 2.0f);
    const auto numberInk = token(silent ? "texto-apoio" : "ligado-texto");
    if (ch.group) {
        draw::drawSvg(g, number.withSizeKeepingCentre(16.0f, 12.0f), 16.0f, 12.0f, draw::kStroke + draw::strokeWidth(1.6f),
                      "<path d=\"M1.5 2h5l1.5 2h6.5v7h-13z\"/>", numberInk);
    } else {
        drawText(g, juce::String(ch.number), number, fonts::text(14.0f, 700), numberInk, juce::Justification::centred);
    }
    hits_.push_back({number, MixAct::mute, ch.id, 0.0});
    body.removeFromBottom(3.0f);
    const auto knob = body.removeFromBottom(34.0f).withSizeKeepingCentre(34.0f, 34.0f);
    drawPanArc(g, knob, ch.pan, silent ? token("faixa-muda") : ch.tint.fio);
    hits_.push_back({knob, MixAct::pan, ch.id, ch.pan});
    g.restoreState();
}

// Linhas de efeito: o que a altura deixa; a última mostra "+N" (abre a lista) e o "+" de inserir.
void MixerStrips::paintRows(juce::Graphics& g, juce::Rectangle<float>& body, const ChannelModel& ch)
{
    const int rows = effectRows(static_cast<double>(getHeight()) + 13.0, longestChain());  // + 13: a faixa tem 13 px a menos que o painel
    auto list = body.removeFromTop(static_cast<float>(rows) * (kRowH + kRowGap) - kRowGap);
    const auto next = [&list] {
        const auto row = list.removeFromTop(kRowH);
        list.removeFromTop(kRowGap);
        return row;
    };
    if (ch.group) {
        drawText(g, "Grupo, " + juce::String(ch.childCount) + (ch.childCount == 1 ? " faixa" : " faixas"),
                 next().reduced(2.0f, 0.0f), fonts::text(11.0f), token("texto-apoio"), juce::Justification::centredLeft);
    }
    const int instrument = ch.instrument.isNotEmpty() ? 1 : 0;
    const int total = chainLength(ch);
    const int shown = std::min(ch.group ? rows - 1 : rows, total);
    const auto nameOf = [&](int i) {
        if (i < instrument) {
            return ch.instrument;
        }
        const auto index = static_cast<std::size_t>(i - instrument);
        return index < ch.effects.size() ? effectTitle(ch.effects[index]) : ch.plugins[index - ch.effects.size()];
    };
    for (int i = 0; i < shown; ++i) {
        auto row = next();
        const bool last = i == shown - 1;
        const bool junta = last && total > shown;
        if (last && (total >= rows || ch.group)) {
            const auto add = row.removeFromRight(17.0f);
            row.removeFromRight(3.0f);
            drawAdd(g, add, 13.0f);
            hits_.push_back({add, MixAct::effectAdd, ch.id});
        }
        const int effect = i - instrument;
        const bool native = effect >= 0 && effect < static_cast<int>(ch.effects.size());
        drawSlot(g, row, nameOf(i), !native || ch.effects[static_cast<std::size_t>(effect)].enabled,
                 junta ? "+" + juce::String(total - shown) : juce::String{}, false);
        if (junta) {
            hits_.push_back({row, MixAct::effectList, ch.id});
        } else if (i < instrument) {
            hits_.push_back({row, MixAct::instrument, ch.id});
        } else if (native) {
            hits_.push_back({row, MixAct::effect, ch.id, static_cast<double>(effect),
                             ch.effects[static_cast<std::size_t>(effect)].id});
        }
    }
    if (total < rows) {
        const auto add = next();
        if (!add.isEmpty()) {
            drawAdd(g, add, 13.0f);
            hits_.push_back({add, MixAct::effectAdd, ch.id});
        }
    }
}

void MixerStrips::onClick(const MixHit& hit)
{
    if (hit.act == MixAct::instrument) {
        if (onInstrument) {
            onInstrument(hit.row, *this, hit.area.getSmallestIntegerContainer());
        }
        return;
    }
    if (hit.act == MixAct::input) {
        chooseInput(hit);
        return;
    }
    if (hit.act == MixAct::peak) {
        resetPeaks(hit.row);
        return;
    }
    const auto found = std::find_if(channels_.begin(), channels_.end(), [&](const ChannelModel& ch) { return ch.id == hit.row; });
    if (found == channels_.end()) {
        return;
    }
    switch (hit.act) {
        case MixAct::mute: report(backend_.mixer().setMute(hit.row, !found->muted)); break;
        case MixAct::solo: report(soloTrack(backend_, hit.row, !found->solo)); break;
        case MixAct::arm: report(armTrack(backend_, hit.row, !found->armed)); break;
        case MixAct::monitor:
            report(backend_.tracks().setMonitor(hit.row, static_cast<MonitorMode>(static_cast<int>(hit.value))));
            break;
        default: break;
    }
}

// Canais da placa aberta, relidos a cada abertura.
void MixerStrips::chooseInput(const MixHit& hit)
{
    juce::PopupMenu menu;
    menu.addItem(1, juce::String::fromUTF8("Padr\xc3\xa3o"));
    std::vector<std::string> keys;
    for (const auto& channel : backend_.devices().inputChannels()) {
        if (const auto label = inputMenuLabel(channel)) {
            keys.push_back(channel.key);
            menu.addItem(static_cast<int>(keys.size()) + 1, juce::String::fromUTF8(label->c_str()));
        }
    }
    const auto area = localAreaToGlobal(hit.area.getSmallestIntegerContainer());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(area),
                       [safe = juce::Component::SafePointer<MixerStrips>{this}, track = hit.row, keys](int result) {
                           if (safe == nullptr || result <= 0 || result > static_cast<int>(keys.size()) + 1) {
                               return;
                           }
                           std::optional<std::string> input;
                           if (result > 1) {
                               input = keys[static_cast<std::size_t>(result - 2)];
                           }
                           safe->report(safe->backend_.tracks().setInput(track, input));
                           safe->changed();
                       });
}

bool MixerStrips::setGain(const MixHit& hit, double db, bool continuing)
{
    const auto gain = GainDb::from(db);
    if (!gain) {
        return false;
    }
    const auto status = backend_.mixer().setGain(hit.row, *gain, continuing);
    report(status);
    return status.ok();
}

bool MixerStrips::setPan(const MixHit& hit, double pan, bool continuing)
{
    const auto value = Pan::from(pan);
    if (!value) {
        return false;
    }
    const auto status = backend_.mixer().setPan(hit.row, *value, continuing);
    report(status);
    return status.ok();
}
}  // namespace daw::ui::mixer
