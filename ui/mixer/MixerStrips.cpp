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

namespace {
constexpr float kPadL = 10.0f;
constexpr float kPadR = 8.0f;
constexpr float kPadV = 8.0f;
constexpr float kPanH = 34.0f;
constexpr float kKeyH = 24.0f;
}  // namespace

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
    // cartão com cantos; cabeçalho e conteúdo são recortados por ele
    juce::Path card;
    card.addRoundedRectangle(area, 4.0f);
    g.setColour(token("superficie-2"));
    g.fillPath(card);
    g.saveState();
    g.reduceClipRegion(card);

    const auto head = area.withHeight(kHeaderH);
    const auto ink = token(ch.muted ? "texto-inverso" : "texto");
    g.setColour(ch.muted ? token("faixa-muda") : ch.tint.bg);
    g.fillRect(head);
    g.setColour(ch.muted ? token("faixa-muda") : ch.tint.fio);
    g.drawRect(head.reduced(0.5f), 1.0f);
    const auto headInk = ch.muted ? ink : juce::Colour{ch.tint.ink};
    const auto nameFont = fonts::text(12.0f, 700);
    float nameX = head.getX() + kPadL;
    if (!ch.group) {
        const float numberW = nameFont.getStringWidthFloat(juce::String(ch.number)) + 2.0f;
        drawText(g, juce::String(ch.number), {nameX, head.getY(), numberW, kHeaderH}, nameFont, headInk,
                 juce::Justification::centredLeft);
        nameX += numberW + 7.0f;
    }
    drawText(g, ch.name, {nameX, head.getY(), head.getRight() - nameX - 4.0f, kHeaderH}, nameFont, headInk,
             juce::Justification::centredLeft);

    // corpo: coluna da esquerda (plugins, pan, M S R) e coluna do fader e medidor
    const float innerL = area.getX() + kPadL;
    const float innerR = area.getRight() - kPadR;
    const float innerT = area.getY() + kHeaderH + kPadV;
    const float innerB = area.getBottom() - kPadV;
    const float colX = innerR - kColW;
    const float leftW = colX - 8.0f - innerL;
    const auto apoio = token("texto-apoio");

    float y = innerT;
    for (const auto& plugin : ch.plugins) {
        drawSlot(g, {innerL, y, leftW, kSlotH}, plugin, 7.0f);
        y += kSlotH + 4.0f;
    }
    if (ch.group) {
        drawText(g, "Grupo, " + juce::String(ch.childCount) + (ch.childCount == 1 ? " faixa" : " faixas"), {innerL, y, leftW, 16.0f}, fonts::text(12.0f, 500),
                 apoio, juce::Justification::centredLeft);
    } else {
        // inserir plugin: sem porta na fase 3, fica desabilitado
        g.setColour(token("superficie"));
        g.fillRoundedRectangle({innerL, y, leftW, kSlotH}, 2.0f);
        drawText(g, "+", {innerL, y, leftW, kSlotH}, fonts::text(14.0f, 500), token("texto-desabilitado"),
                 juce::Justification::centred);
    }

    const float keysY = innerB - kKeyH;
    const float panY = keysY - 4.0f - kPanH;
    const juce::Rectangle<float> knob{innerL, panY, kPanH, kPanH};
    drawPanKnob(g, knob, ch.pan, ch.muted ? token("faixa-muda") : ch.tint.fio);
    hits_.push_back({knob, MixAct::pan, ch.id, ch.pan});
    drawText(g, "Pan", {innerL + 42.0f, panY + 2.0f, 60.0f, 14.0f}, fonts::text(11.0f, 500), apoio,
             juce::Justification::centredLeft);
    drawText(g, panLabel(ch.pan), {innerL + 42.0f, panY + 16.0f, 80.0f, 20.0f}, fonts::number(16.0f, 500),
             token("texto"), juce::Justification::centredLeft);

    const int keys = ch.group ? 2 : 3;
    const float keyW = (leftW - 3.0f * static_cast<float>(keys - 1)) / static_cast<float>(keys);
    const auto keyArea = [&](int index) {
        return juce::Rectangle<float>{innerL + static_cast<float>(index) * (keyW + 3.0f), keysY, keyW, kKeyH};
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

    // pico, nível e valor do fader
    const juce::Rectangle<float> peak{colX, innerT, kColW, 20.0f};
    drawPeak(g, peak, ch.peakDb);
    hits_.push_back({peak, MixAct::peak, ch.id, 0.0});
    drawLevel(g, {colX, innerT + 22.0f, kColW, 16.0f}, ch.levelDb);
    drawVisor(g, {colX, innerB - 24.0f, kColW, 24.0f}, draw::dbLabel(ch.gainDb, true));

    // fader e medidor entre o nível e o visor (padding de 8 px em cima e embaixo, como no design)
    const float faderTop = innerT + 40.0f + 8.0f;
    const float faderBottom = innerB - 26.0f - 8.0f;
    const juce::Rectangle<float> faderArea{colX, faderTop, kColW - 22.0f, faderBottom - faderTop};
    drawFader(g, faderArea, ch.gainDb, kThumbW, true);
    hits_.push_back({faderArea.expanded(6.0f, 0.0f), MixAct::fader, ch.id, ch.gainDb});
    drawMeterPair(g, {colX + kColW - 16.0f, faderTop, 16.0f, faderBottom - faderTop}, 7.0f, ch.levelDb, ch.peakDb);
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
