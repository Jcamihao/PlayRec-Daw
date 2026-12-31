#include "ui/timeline/TrackIconArt.h"
#include "ui/mixer/MixerStrips.h"

#include "core/GainDb.h"
#include "core/Pan.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/widgets/DropOutline.h"

#include <algorithm>

namespace daw::ui::mixer {
using draw::drawText;

MixerStrips::MixerStrips(Backend& backend) : MixerSurface(backend) {}

void MixerStrips::setChannels(std::vector<ChannelModel> channels)
{
    channels_ = std::move(channels);
    repaint();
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
    float x = 0.0f;
    for (const auto& channel : channels_) {
        paintStrip(g, {x, 0.0f, stripW_, area.getHeight()}, channel);
        x += stripW_ + kStripGap;
    }
    paintEffectDrag(g);
    paintDrop(g);
}

juce::Rectangle<float> MixerStrips::stripArea(std::size_t index) const
{
    const float x = (tall_ ? kStripPad : 0.0f) + static_cast<float>(index) * (stripW_ + kStripGap);
    const float top = tall_ ? kCardTop : 0.0f;
    return {x, top, stripW_, static_cast<float>(getHeight()) - top};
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

void MixerStrips::paintStrip(juce::Graphics& g, juce::Rectangle<float> area, const ChannelModel& ch)
{
    // painel inferior (140 x 278): à esquerda, plugin, pan e M S R; à direita, pico, nível, fader e visor
    juce::Path path;
    path.addRoundedRectangle(area, 4.0f);
    g.setColour(token("superficie-2"));
    g.fillPath(path);
    g.saveState();
    g.reduceClipRegion(path);

    const auto inner = area.reduced(4.0f, 6.0f);  // 132 x 266
    const float ix = inner.getX();
    const float iy = inner.getY();
    const float leftW = 60.0f;
    const float rightX = ix + 64.0f;
    const float rightW = 68.0f;
    const auto head = inner.withHeight(22.0f);
    g.setColour(ch.muted ? token("faixa-muda") : ch.tint.bg);
    g.fillRect(head);
    const auto ink = ch.muted ? token("texto-inverso") : juce::Colour{ch.tint.ink};
    const juce::String title = ch.group ? ch.name : juce::String(ch.number) + " " + ch.name;
    if (!ch.group && ch.icon) {
        // número, ícone de 17 px, nome (design FolhaIcoFaixa: Painel 17 px entre o número e o nome)
        drawText(g, juce::String(ch.number), {head.getX() + 6.0f, head.getY(), 14.0f, head.getHeight()}, fonts::text(11.0f, 700), ink,
                 juce::Justification::centredLeft);
        draw::drawSvg(g, {head.getX() + 22.0f, head.getY() + 2.5f, 17.0f, 17.0f}, 24.0f, 24.0f, draw::kStroke + draw::strokeWidth(1.6f),
                      std::string{daw::ui::trackIconBody(*ch.icon)}, ink);
        drawText(g, ch.name, {head.getX() + 43.0f, head.getY(), head.getWidth() - 49.0f, head.getHeight()}, fonts::text(11.0f, 700), ink,
                 juce::Justification::centredLeft);
    } else {
        drawText(g, title, head.reduced(6.0f, 0.0f), fonts::text(11.0f, 700), ink, juce::Justification::centredLeft);
    }

    // esquerda: efeitos (o primeiro e quantos mais) com o botão de inserir, pan e M S R
    const juce::Rectangle<float> slot{ix, iy + 28.0f, leftW - 18.0f, 22.0f};
    const juce::Rectangle<float> add{slot.getRight() + 2.0f, slot.getY(), 16.0f, 22.0f};
    const auto missing = std::find_if(ch.plugins.begin(), ch.plugins.end(),
                                      [](const juce::String& plugin) { return plugin.endsWith(kMissing); });
    const auto total = static_cast<int>(ch.effects.size() + ch.plugins.size());
    if (ch.instrument.isNotEmpty()) {
        // faixa MIDI: o espaço é do instrumento; os efeitos viram "+N", que abre a lista
        const juce::Rectangle<float> more{slot.getRight() - (total > 0 ? 16.0f : 0.0f), slot.getY(), total > 0 ? 16.0f : 0.0f, 22.0f};
        const auto name = slot.withRight(more.getX());
        drawSlot(g, name, ch.instrument, 3.0f);
        hits_.push_back({name, MixAct::instrument, ch.id});
        if (total > 0) {
            drawEffectSlot(g, more, "+" + juce::String(total), true);
            hits_.push_back({more, MixAct::effectList, ch.id});
        }
    } else if (missing != ch.plugins.end()) {
        drawSlot(g, slot, *missing, 3.0f);  // o aviso vem antes da lista
    } else if (total > 0) {
        const bool effect = !ch.effects.empty();
        const juce::String name = effect ? effectTitle(ch.effects.front()) : ch.plugins.front();
        const juce::String more = total > 1 ? " +" + juce::String(total - 1) : juce::String{};
        // o nome corta para "+N" caber sempre
        drawEffectSlot(g, slot, juce::String{}, true);
        auto text = slot.reduced(3.0f, 0.0f);
        if (more.isNotEmpty()) {
            drawText(g, more.trim(), text.removeFromRight(14.0f), fonts::text(10.0f, 600), token("texto-apoio"),
                     juce::Justification::centredRight);
        }
        drawText(g, name, text, fonts::text(10.0f, 600),
                 token(effect && !ch.effects.front().enabled ? "texto-desabilitado" : "texto"),
                 juce::Justification::centredLeft);
    } else if (ch.group) {
        drawText(g, juce::String(ch.childCount) + (ch.childCount == 1 ? " faixa" : " faixas"), slot.reduced(2.0f, 0.0f),
                 fonts::text(10.0f, 500), token("texto-apoio"), juce::Justification::centredLeft);
    } else {
        g.setColour(token("superficie"));
        g.fillRoundedRectangle(slot, 2.0f);
    }
    if (!ch.effects.empty() && ch.instrument.isEmpty()) {
        hits_.push_back({slot, MixAct::effectList, ch.id});
    }
    drawEffectSlot(g, add, "+", true);
    hits_.push_back({add, MixAct::effectAdd, ch.id});
    const juce::Rectangle<float> knob{ix, iy + 58.0f, 30.0f, 30.0f};
    drawPanKnob(g, knob, ch.pan, ch.muted ? token("faixa-muda") : ch.tint.fio);
    hits_.push_back({knob, MixAct::pan, ch.id, ch.pan});
    drawText(g, "Pan", {ix + 36.0f, iy + 60.0f, 24.0f, 12.0f}, fonts::text(10.0f, 500), token("texto-apoio"),
             juce::Justification::centredLeft);
    drawText(g, panLabel(ch.pan), {ix + 36.0f, iy + 74.0f, 26.0f, 16.0f}, fonts::number(12.0f, 500), token("texto"),
             juce::Justification::centredLeft);

    const float keysY = iy + 242.0f;
    const int keys = ch.group ? 2 : 3;
    const float keyW = (leftW - 3.0f * static_cast<float>(keys - 1)) / static_cast<float>(keys);
    const auto keyArea = [&](int index) {
        return juce::Rectangle<float>{ix + static_cast<float>(index) * (keyW + 3.0f), keysY, keyW, 24.0f};
    };
    drawKeyButton(g, keyArea(0), "M", ch.muted ? "mute" : "controle", ch.muted, ch.muted ? "mute-texto" : "texto");
    hits_.push_back({keyArea(0), MixAct::mute, ch.id, 0.0});
    drawKeyButton(g, keyArea(1), "S", ch.solo ? "ligado" : "controle", ch.solo, ch.solo ? "ligado-texto" : "texto");
    hits_.push_back({keyArea(1), MixAct::solo, ch.id, 0.0});
    if (!ch.group) {
        drawArm(g, keyArea(2), ch.armed, ch.canArm);
        if (ch.canArm) {
            hits_.push_back({keyArea(2), MixAct::arm, ch.id, 0.0});
        }
    }

    // direita: pico, nível, fader com escala e medidor, e o visor de dB alinhado com M S R
    const juce::Rectangle<float> peak{rightX, iy + 28.0f, rightW, 18.0f};
    drawPeakMini(g, peak, ch.peakDb);
    hits_.push_back({peak, MixAct::peak, ch.id, 0.0});
    drawLevelMini(g, {rightX, iy + 50.0f, rightW, 18.0f}, ch.levelDb);
    const auto fader = drawFaderZone(g, {rightX, iy + 74.0f, rightW, 158.0f}, ch.gainDb, ch.levelDb, ch.peakDb);
    hits_.push_back({fader.expanded(6.0f, 0.0f), MixAct::fader, ch.id, ch.gainDb});
    drawCompactVisor(g, {rightX, keysY, rightW, 24.0f}, draw::dbLabel(ch.gainDb, true));
    g.restoreState();
}

void MixerStrips::onClick(const MixHit& hit)
{
    if (hit.act == MixAct::instrument) {
        if (onInstrument) {
            onInstrument(hit.row, *this, hit.area.getSmallestIntegerContainer());
        }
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
        case MixAct::solo: report(backend_.mixer().setSolo(hit.row, !found->solo)); break;
        case MixAct::arm: report(backend_.tracks().arm(hit.row, !found->armed)); break;
        default: break;
    }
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