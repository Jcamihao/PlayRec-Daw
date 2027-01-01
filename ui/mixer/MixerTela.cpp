// Mixer em tela cheia (mockup Canais.dc.html): canais de 120 px com rótulos à esquerda e o master.
#include "ui/mixer/MixerMaster.h"
#include "ui/mixer/MixerStrips.h"
#include "ui/mixer/MixerTall.h"

#include "ui/mixer/MixerScale.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TrackIconArt.h"
#include "ui/widgets/LevelMeter.h"

#include <algorithm>

namespace daw::ui::mixer {
using draw::drawText;

namespace {
constexpr float kGap = 6.0f;
constexpr float kEntryH = 32.0f;
constexpr float kMonitorH = 22.0f;
constexpr float kAutoH = 32.0f;
constexpr float kIconH = 30.0f;
constexpr float kPanH = 46.0f;
constexpr float kValueH = 24.0f;
constexpr float kKeysH = 26.0f;
constexpr float kFaderMinH = 80.0f;

// Linhas da tela cheia, de cima para baixo: os canais, o master e os rótulos usam as mesmas alturas.
struct TallRows {
    juce::Rectangle<float> entry, monitor, effects, automation, icon, pan, values, fader, keys;
};

TallRows tallRows(juce::Rectangle<float> body, float fxH)
{
    TallRows rows;
    const auto take = [&body](float height) {
        const auto row = body.removeFromTop(height);
        body.removeFromTop(kGap);
        return row;
    };
    rows.entry = take(kEntryH);
    rows.monitor = take(kMonitorH);
    rows.effects = take(fxH);
    rows.automation = take(kAutoH);
    rows.icon = take(kIconH);
    rows.pan = take(kPanH);
    rows.values = take(kValueH);
    rows.keys = body.removeFromBottom(kKeysH);
    body.removeFromBottom(kGap);
    rows.fader = body.withHeight(std::max(kFaderMinH, body.getHeight())).withTrimmedTop(10.0f).withTrimmedBottom(8.0f);
    return rows;
}

// corpo do canal: acima do nome, com a folga do mockup (8 7 6)
juce::Rectangle<float> bodyOf(juce::Rectangle<float> strip)
{
    strip.removeFromBottom(kFooterH);
    strip.removeFromTop(8.0f);
    strip.removeFromBottom(6.0f);
    return strip.reduced(7.0f, 0.0f);
}

// Tracinhos, trilho com a tampa, números e medidor, centrados no corpo. Registra o arrasto e devolve nada.
void drawTallFader(juce::Graphics& g, juce::Rectangle<float> zone, const ChannelModel& ch, Id row, std::vector<MixHit>& hits)
{
    const float left = zone.getCentreX() - 43.5f;
    const float height = zone.getHeight();
    const auto at = [&](double db) {
        return zone.getBottom() - static_cast<float>(draw::heightOfDb(db) / 100.0) * height;
    };
    const float labelPx = std::clamp(0.026f * height, 9.0f, 12.0f) / 0.8f;  // fonts::number encolhe 0,8
    const juce::Rectangle<float> track{left + 11.0f, zone.getY(), 34.0f, height};
    g.setColour(token("campo"));
    g.fillRect(track.getCentreX() - 2.0f, track.getY(), 4.0f, height);
    for (const int mark : {6, 3, 0, -3, -6, -9, -12, -18, -24, -40, -100}) {
        const float y = mark == -100 ? zone.getBottom() : at(mark);
        g.setColour(token("texto-desabilitado"));
        g.fillRect(left, y - 1.0f, 7.0f, 1.0f);
        drawText(g, mark == -100 ? draw::kInfinity : juce::String(std::abs(mark)), {left + 49.0f, y - 6.0f, 16.0f, 12.0f},
                 fonts::number(labelPx, 500), token("texto-apoio"), juce::Justification::centred);
    }
    const float capW = std::clamp(0.032f * height + 16.7f, 18.0f, 34.0f);
    const float capH = std::clamp(0.032f * height + 6.7f, 10.0f, 24.0f);
    const juce::Rectangle<float> cap{track.getCentreX() - capW / 2.0f, at(ch.gainDb) - capH / 2.0f, capW, capH};
    g.setColour(token("fader"));
    g.fillRoundedRectangle(cap, 1.0f);
    g.setColour(token("fader-linha"));
    g.fillRect(cap.getX(), cap.getY() + capH * 0.2f, capW, 1.0f);
    g.fillRect(cap.getX(), cap.getBottom() - capH * 0.2f - 1.0f, capW, 1.0f);
    g.setColour(token("gravacao"));
    g.fillRect(cap.getX(), cap.getCentreY() - 1.0f, capW, 2.0f);
    hits.push_back({track, MixAct::fader, row, ch.gainDb});

    // medidor 2 x 8 px: a lâmpada fica 7 px acima do começo da escala
    const double level = ch.levelDb.value_or(-100.0);
    const double peak = ch.peakDb.value_or(-100.0);
    for (int column = 0; column < 2; ++column) {
        const float x = left + 69.0f + static_cast<float>(column) * 10.0f;
        draw::drawMeter(g, {x, zone.getY() - 7.0f, 8.0f, 5.0f}, {x, zone.getY(), 8.0f, height}, level, peak, peak > 0.0,
                        token("texto"));
    }
}

void drawAutomation(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& name)
{
    g.setColour(token("controle"));
    g.fillRoundedRectangle(area, 2.0f);
    const auto font = fonts::text(12.0f, 500);
    if (name.isEmpty()) {
        drawText(g, "Nenhuma", area.reduced(6.0f, 0.0f), font, token("texto-apoio"), juce::Justification::centred);
        return;
    }
    const float width = std::min(area.getWidth() - 12.0f, font.getStringWidthFloat(name) + 15.0f);
    auto text = area.withSizeKeepingCentre(width, area.getHeight());
    const auto diamond = text.removeFromLeft(9.0f).withSizeKeepingCentre(9.0f, 9.0f);
    text.removeFromLeft(6.0f);
    draw::drawSvg(g, diamond, 10.0f, 10.0f, "fill=\"currentColor\"", "<path d=\"M5 .5 9.5 5 5 9.5 .5 5z\"/>", token("lampada"));
    drawText(g, name, text, font, token("texto"), juce::Justification::centredLeft);
}
}  // namespace

void drawTallLabels(juce::Graphics& g, juce::Rectangle<float> area, float fxH)
{
    auto body = area;
    body.removeFromBottom(kFooterH);
    body.removeFromTop(8.0f);
    body.removeFromBottom(6.0f);
    const auto rows = tallRows(body.reduced(9.0f, 0.0f), fxH);
    const auto font = fonts::text(12.0f, 500);
    const auto label = [&](juce::Rectangle<float> row, const char* text) {
        drawText(g, juce::String::fromUTF8(text), row, font, token("texto-apoio"), juce::Justification::centredRight);
    };
    label(rows.entry, "Entrada");
    label(rows.monitor, "Monitor");
    label(rows.effects.withTrimmedTop(6.0f).withHeight(15.0f), "Efeitos");
    label(rows.automation, "Automa\xc3\xa7\xc3\xa3o");
    label(rows.pan, "Pan");
    label(rows.values, "Vol. e pico");
    const float height = rows.fader.getHeight();
    const float labelPx = std::clamp(0.026f * height, 9.0f, 12.0f) / 0.8f;
    for (const int mark : {6, 3, 0, -3, -6, -9, -12, -18, -24, -40, -100}) {
        const float position = mark == -100 ? 0.0f : static_cast<float>(draw::heightOfDb(mark) / 100.0);
        const float y = rows.fader.getBottom() - position * height;
        drawText(g, mark == -100 ? draw::kInfinity : juce::String(std::abs(mark)),
                 {rows.fader.getRight() - 16.0f, y - 6.0f, 16.0f, 12.0f}, fonts::number(labelPx, 500), token("texto-apoio"),
                 juce::Justification::centredRight);
    }
}

void MixerStrips::paintTall(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    if (channels_.empty()) {
        float y = area.getCentreY() - 56.0f;
        drawText(g, "Nenhum canal ainda", {0.0f, y, area.getWidth(), 29.0f}, fonts::title(24.0f), token("texto"),
                 juce::Justification::centred);
        y += 39.0f;
        drawText(g, juce::String::fromUTF8("Cada faixa que você criar ganha um canal aqui."), {0.0f, y, area.getWidth(), 17.0f},
                 fonts::text(14.0f), token("texto-apoio"), juce::Justification::centred);
        y += 37.0f;
        const auto font = fonts::text(13.0f, 600);
        const juce::String audio = juce::String::fromUTF8("Faixa de áudio");
        const float audioW = font.getStringWidthFloat(audio) + 32.0f;
        const float midiW = font.getStringWidthFloat(juce::String{"Faixa MIDI"}) + 32.0f;
        const juce::Rectangle<float> first{(area.getWidth() - audioW - midiW - 8.0f) / 2.0f, y, audioW, 36.0f};
        const juce::Rectangle<float> second{first.getRight() + 8.0f, y, midiW, 36.0f};
        draw::drawKey(g, first, token("destaque"), false, 4.0f);
        drawText(g, audio, first, font, token("destaque-texto"), juce::Justification::centred);
        draw::drawKey(g, second, token("controle"), false, 4.0f);
        drawText(g, "Faixa MIDI", second, font, token("texto"), juce::Justification::centred);
        hits_.push_back({first, MixAct::addAudio, 0, 0.0});
        hits_.push_back({second, MixAct::addMidi, 0, 0.0});
        return;
    }
    const float fxH = effectBoxHeight(longestChain());
    for (std::size_t i = 0; i < channels_.size(); ++i) {
        paintTallStrip(g, stripArea(i), channels_[i], fxH);
    }
}

void MixerStrips::paintTallStrip(juce::Graphics& g, juce::Rectangle<float> area, const ChannelModel& ch, float fxH)
{
    g.saveState();
    g.reduceClipRegion(area.getSmallestIntegerContainer());
    if (ch.selected) {
        g.setColour(token("controle"));
        g.fillRect(area);
    }
    g.setColour(token("borda"));
    g.fillRect(area.getRight() - 1.0f, area.getY(), 1.0f, area.getHeight());

    const auto rows = tallRows(bodyOf(area.withTrimmedRight(1.0f)), fxH);
    const bool silent = ch.muted || ch.outOfSolo;
    const auto muda = token("faixa-muda");

    // entrada: instrumento (faixa MIDI), entrada de áudio ou a soma do grupo
    const bool instrument = !ch.group && ch.midi;
    juce::String entry = ch.group ? juce::String{"Soma do grupo"}
                         : ch.midi ? (ch.instrument.isNotEmpty() ? ch.instrument : juce::String{"Sem instrumento"})
                         : !ch.hasInput ? juce::String{"Sem entrada"}
                         : ch.input.isNotEmpty() ? ch.input
                                                 : juce::String::fromUTF8("Padr\xc3\xa3o");
    const bool own = instrument ? ch.instrument.isNotEmpty() : !ch.group && ch.input.isNotEmpty();
    const bool missing = entry.endsWith(kMissing);
    if (missing) {
        entry = entry.upToLastOccurrenceOf(kMissing, false, false);
    }
    g.setColour(token(missing ? "aviso-fundo" : instrument && own ? "controle-ativo" : "controle"));
    g.fillRoundedRectangle(rows.entry, 2.0f);
    const auto entryInk = token(missing ? "aviso" : own ? "texto" : "texto-apoio");
    auto entryText = rows.entry.reduced(6.0f, 0.0f);
    const char* glyph = ch.group ? "M1.5 2h5l1.5 2h6.5v7h-13z"
                        : ch.midi ? "M2 2h5M8 6h6M3 10h6"
                                  : "M1.5 6v0.1M4.7 3v6M8 1v10M11.3 3.5v5M14.5 6v0.1";
    draw::drawSvg(g, entryText.removeFromLeft(13.0f).withSizeKeepingCentre(13.0f, 11.0f), 16.0f, 12.0f,
                  draw::kStroke + draw::strokeWidth(1.7f), std::string{"<path d=\""} + glyph + "\"/>", entryInk);
    entryText.removeFromLeft(6.0f);
    drawText(g, entry, entryText, fonts::text(12.0f, 500), entryInk, juce::Justification::centredLeft);
    if (instrument) {
        hits_.push_back({rows.entry, MixAct::instrument, ch.id});
    } else if (!ch.group) {
        hits_.push_back({rows.entry, MixAct::input, ch.id});
    }

    if (!ch.group) {
        drawMonitor(g, rows.monitor, ch.monitor, ch.id, ch.midi || ch.hasInput, true, hits_);
    }

    // efeitos e plugins numa caixa; o que não cabe vira "+N", que abre a lista
    g.setColour(token("campo"));
    g.fillRoundedRectangle(rows.effects, 2.0f);
    auto list = rows.effects.reduced(3.0f);
    const auto next = [&list] {
        const auto row = list.removeFromTop(20.0f);
        list.removeFromTop(2.0f);
        return row;
    };
    const int total = static_cast<int>(ch.effects.size() + ch.plugins.size());
    const int fits = static_cast<int>((list.getHeight() + 2.0f) / 22.0f) - 1;
    const int shown = total <= fits ? total : fits - 1;
    for (int i = 0; i < shown; ++i) {
        const auto row = next();
        if (i < static_cast<int>(ch.effects.size())) {
            const auto& effect = ch.effects[static_cast<std::size_t>(i)];
            drawSlot(g, row, effectTitle(effect), effect.enabled, {}, true);
            hits_.push_back({row, MixAct::effect, ch.id, static_cast<double>(i), effect.id});
        } else {
            drawSlot(g, row, ch.plugins[static_cast<std::size_t>(i) - ch.effects.size()], true, {}, true);
        }
    }
    if (shown < total) {
        const auto row = next();
        drawSlot(g, row, "+" + juce::String(total - shown), true, {}, true);
        hits_.push_back({row, MixAct::effectList, ch.id});
    }
    const auto add = next();
    drawAdd(g, add, 14.0f);
    hits_.push_back({add, MixAct::effectAdd, ch.id});
    if (ch.group) {
        const juce::String inside = juce::String(ch.childCount) + (ch.childCount == 1 ? " faixa" : " faixas") +
                                    (ch.shut && ch.childCount > 0 ? ": " + ch.childNames : juce::String{});
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(12.0f));
        g.drawFittedText(inside, list.reduced(4.0f).getSmallestIntegerContainer(), juce::Justification::topLeft, 4, 1.0f);
    }

    drawAutomation(g, rows.automation, ch.group ? juce::String{} : ch.automation);

    const auto iconBox = rows.icon.withSizeKeepingCentre(44.0f, kIconH);
    const auto med = silent ? muda : ch.tint.fio;
    if (ch.group || ch.icon) {
        g.setColour(token("campo"));
        g.fillRoundedRectangle(iconBox, 1.0f);
        draw::drawSvg(g, iconBox.withSizeKeepingCentre(24.0f, 24.0f), 24.0f, 24.0f, draw::kStroke + draw::strokeWidth(1.7f),
                      ch.group ? std::string{"<path d=\"M3 5h6l2 2.5h10V19H3z\"/>"} : std::string{daw::ui::trackIconBody(*ch.icon)},
                      med);
    }

    const auto knob = rows.pan.withSizeKeepingCentre(42.0f, 42.0f);
    drawPanKnob(g, knob, ch.pan, med);
    hits_.push_back({knob, MixAct::pan, ch.id, ch.pan});

    auto values = rows.values;
    drawVolume(g, values.removeFromLeft((values.getWidth() - 4.0f) / 2.0f), ch.gainDb, 16.0f, false);
    values.removeFromLeft(4.0f);
    drawPeakValue(g, values, ch.peakDb, 1.0f);
    hits_.push_back({values, MixAct::peak, ch.id, 0.0});

    drawTallFader(g, rows.fader, ch, ch.id, hits_);

    auto keys = rows.keys;
    const int count = ch.group ? 2 : 3;
    const float keyW = (keys.getWidth() - 3.0f * static_cast<float>(count - 1)) / static_cast<float>(count);
    const auto nextKey = [&] {
        const auto key = keys.removeFromLeft(keyW);
        keys.removeFromLeft(3.0f);
        return key;
    };
    const auto mute = nextKey();
    drawKeyButton(g, mute, "M", 12.0f, ch.muted ? "mute" : "controle", ch.muted, ch.muted ? "mute-texto" : "texto");
    hits_.push_back({mute, MixAct::mute, ch.id, 0.0});
    const auto solo = nextKey();
    drawKeyButton(g, solo, "S", 12.0f, ch.solo ? "solo" : "controle", ch.solo, ch.solo ? "solo-texto" : "texto");
    hits_.push_back({solo, MixAct::solo, ch.id, 0.0});
    if (!ch.group) {
        const auto arm = nextKey();
        drawArm(g, arm, ch.armed, ch.canArm);
        if (ch.canArm) {
            hits_.push_back({arm, MixAct::arm, ch.id, 0.0});
        }
    }

    // nome, na cor da faixa
    const auto name = area.withTrimmedRight(1.0f).removeFromBottom(kFooterH);
    g.setColour(ch.outOfSolo ? token("superficie") : ch.muted ? muda : ch.tint.bg);
    g.fillRect(name);
    if (!silent) {
        g.setColour(ch.tint.fio);
        g.drawRect(name, 1.0f);
    }
    const auto ink = ch.outOfSolo ? token("texto-apoio") : ch.muted ? token("texto-inverso") : juce::Colour{ch.tint.ink};
    const auto font = fonts::text(13.0f, 700);
    auto text = name.reduced(7.0f, 0.0f);
    if (ch.group) {
        const auto chevron = text.removeFromLeft(18.0f).withSizeKeepingCentre(18.0f, 22.0f);
        draw::drawSvg(g, chevron.withSizeKeepingCentre(12.0f, 12.0f), 16.0f, 16.0f, draw::kStroke + draw::strokeWidth(2.5f),
                      ch.shut ? "<path d=\"M5.5 3 10.5 8 5.5 13\"/>" : "<path d=\"M10.5 3 5.5 8 10.5 13\"/>", ink);
        hits_.push_back({chevron, MixAct::group, ch.id, 0.0});
        drawText(g, ch.name, text, font, ink, juce::Justification::centred);
    } else {
        drawText(g, juce::String(ch.number) + "  " + ch.name, text, font, ink, juce::Justification::centred);
    }
    g.restoreState();
}

// Master (130 px): mesmas linhas dos canais, sem entrada, monitor, ícone nem pan.
void MixerMaster::paintTall(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRect(area);
    g.setColour(token("borda"));
    g.fillRect(area.withWidth(1.0f));
    const auto strip = area.withTrimmedLeft(1.0f);
    auto body = bodyOf(strip);
    const auto rows = tallRows(body.reduced(2.0f, 0.0f), fxH_);

    g.setColour(token("campo").withMultipliedAlpha(0.6f));
    g.fillRoundedRectangle(rows.entry, 2.0f);
    g.fillRoundedRectangle(rows.monitor, 2.0f);
    g.setColour(token("campo"));
    g.fillRoundedRectangle(rows.effects, 2.0f);
    drawAutomation(g, rows.automation, {});

    auto values = rows.values;
    drawVolume(g, values.removeFromLeft((values.getWidth() - 4.0f) / 2.0f), master_.gainDb, 16.0f, false);
    values.removeFromLeft(4.0f);
    drawPeakValue(g, values, master_.peakDb, 1.0f);
    hits_.push_back({values, MixAct::peak, master_.id, 0.0});

    drawTallFader(g, rows.fader, master_, master_.id, hits_);
    drawKeyButton(g, rows.keys, "M", 12.0f, "controle", false, "texto");  // o motor não silencia o master

    const auto name = strip.withTop(strip.getBottom() - kFooterH);
    g.setColour(token("texto"));
    g.fillRect(name);
    drawText(g, "Master", name, fonts::text(13.0f, 700), token("texto-inverso"), juce::Justification::centred);
}
}  // namespace daw::ui::mixer
