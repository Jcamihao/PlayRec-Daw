#include "ui/mixer/MixerStrips.h"

#include "core/GainDb.h"
#include "core/Pan.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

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
}

void MixerStrips::paintStrip(juce::Graphics& g, juce::Rectangle<float> area, const ChannelModel& ch)
{
    // painel inferior: cartão de 120 px com as peças do mixer em tamanho compacto (cabe nos 140 px)
    const auto card = area.reduced(0.0f, compact::kCardInsetY);
    juce::Path path;
    path.addRoundedRectangle(card, 4.0f);
    g.setColour(token("superficie-2"));
    g.fillPath(path);
    g.saveState();
    g.reduceClipRegion(path);

    const auto inner = card.reduced(compact::kInset);
    const auto head = inner.withHeight(compact::kHeadH);
    g.setColour(ch.muted ? token("faixa-muda") : ch.tint.bg);
    g.fillRect(head);
    const auto ink = ch.muted ? token("texto-inverso") : juce::Colour{ch.tint.ink};
    const juce::String title = ch.group ? ch.name : juce::String(ch.number) + " " + ch.name;
    drawText(g, title, head.reduced(6.0f, 0.0f), fonts::text(11.0f, 700), ink, juce::Justification::centredLeft);

    const auto peak = drawCompactReadings(g, inner, ch.peakDb, ch.levelDb);
    hits_.push_back({peak, MixAct::peak, ch.id, 0.0});

    const auto fader = drawCompactFader(g, inner, ch.gainDb, ch.levelDb, ch.peakDb);
    hits_.push_back({fader.expanded(6.0f, 0.0f), MixAct::fader, ch.id, ch.gainDb});

    // pan (bolinha) e visor de dB
    const juce::Rectangle<float> knob{inner.getX(), inner.getY() + compact::kPanY, compact::kRowH, compact::kRowH};
    drawPanKnob(g, knob, ch.pan, ch.muted ? token("faixa-muda") : ch.tint.fio);
    hits_.push_back({knob, MixAct::pan, ch.id, ch.pan});
    drawCompactVisor(g, {knob.getRight() + 4.0f, knob.getY(), inner.getRight() - knob.getRight() - 4.0f, compact::kRowH},
                     draw::dbLabel(ch.gainDb, true));

    // M, S e R (grupo: só M e S)
    const int keys = ch.group ? 2 : 3;
    const float keyW = (inner.getWidth() - 3.0f * static_cast<float>(keys - 1)) / static_cast<float>(keys);
    const auto keyArea = [&](int index) {
        return juce::Rectangle<float>{inner.getX() + static_cast<float>(index) * (keyW + 3.0f), inner.getY() + compact::kKeysY, keyW,
                                      compact::kRowH};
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
    g.restoreState();
}

void MixerStrips::onClick(const MixHit& hit)
{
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
