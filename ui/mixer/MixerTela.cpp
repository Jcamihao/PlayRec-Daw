// Mixer em tela cheia (mockup MixerTela / Canais.dc.html): canais estreitos e altos e o master.
#include "ui/timeline/TrackIconArt.h"
#include "ui/mixer/MixerMaster.h"
#include "ui/mixer/MixerStrips.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>
#include <cmath>

namespace daw::ui::mixer {
using draw::drawText;

namespace {
constexpr float kBarH = 5.0f;       // faixa colorida do grupo
constexpr float kHeadH = 48.0f;
constexpr float kStatusH = 20.0f;
constexpr float kGap = 7.0f;
constexpr float kKnob = 40.0f;
constexpr float kPeakBlockH = 39.0f;
constexpr float kVisorH = 24.0f;
constexpr float kKeyH = 26.0f;
constexpr float kScaleW = 27.0f;
constexpr float kFaderPadTop = 9.0f;
constexpr float kFaderPadBottom = 8.0f;
constexpr float kAboveStrips = 102.0f;  // título, transporte e abas: completa a altura da janela (15vh)
constexpr float kEmptyRight = 8.0f;
const std::vector<int> kScale{6, 0, -6, -12, -20, -40, -100};

bool clips(const std::optional<double>& peakDb)
{
    return peakDb && *peakDb > 0.0;
}

juce::String valueOrDash(const std::optional<double>& db)
{
    return db ? draw::dbLabel(*db) : juce::String::fromUTF8("\xe2\x80\x94");
}

// Caixa de pico sem rótulo (o rótulo fica acima, no canal; o master o mostra dentro).
void drawPeakBox(juce::Graphics& g, juce::Rectangle<float> area, const std::optional<double>& peakDb, bool named)
{
    const bool clip = clips(peakDb);
    g.setColour(token(clip ? "gravacao" : "visor"));
    g.fillRoundedRectangle(area, 1.0f);
    g.setColour(token(clip ? "gravacao-texto" : "borda"));
    g.drawRoundedRectangle(area.reduced(0.5f), 1.0f, 1.0f);
    const auto ink = token(clip ? "gravacao-texto" : "visor-texto");
    auto text = area.reduced(4.0f, 0.0f);
    if (clip) {
        draw::drawSvg(g, {text.getX(), area.getCentreY() - 5.5f, 11.0f, 11.0f}, 12.0f, 12.0f, "fill=\"currentColor\"",
                      "<path d=\"M6 .6 11.7 11H.3zM5.3 4v3.6h1.4V4zM5.3 8.5v1.4h1.4V8.5z\" fill-rule=\"evenodd\"/>", ink);
        text.removeFromLeft(12.0f);
    }
    if (named) {
        drawText(g, clip ? "Clip" : "Pico", text, fonts::text(11.0f, 600), ink, juce::Justification::centredLeft);
    }
    drawText(g, valueOrDash(peakDb), text, fonts::number(15.0f, 500), ink,
             named ? juce::Justification::centredRight : juce::Justification::centred);
}

// Trilho, marca de 0 dB de ponta a ponta e polegar, com a escala à esquerda.
juce::Rectangle<float> drawTallFader(juce::Graphics& g, juce::Rectangle<float> area, float faderX, float faderW, double gainDb)
{
    const float top = area.getY() + kFaderPadTop;
    const float height = std::max(1.0f, area.getHeight() - kFaderPadTop - kFaderPadBottom);
    const juce::Rectangle<float> fader{faderX, top, faderW, height};
    drawScale(g, {area.getX(), top, kScaleW, height}, kScale, 13.0f);
    drawFader(g, fader, gainDb, kThumbW, false);
    g.setColour(token("texto-desabilitado"));
    g.fillRect(fader.getX(), fader.getBottom() - 0.708f * height - 1.0f, faderW, 1.0f);
    // o polegar volta por cima da marca
    const auto position = static_cast<float>(std::clamp(draw::heightOfDb(gainDb) / 100.0, 0.0, 1.0));
    const juce::Rectangle<float> thumb{fader.getCentreX() - kThumbW / 2.0f, fader.getBottom() - position * height - 8.0f,
                                       kThumbW, 16.0f};
    g.setColour(token("fader"));
    g.fillRoundedRectangle(thumb, 2.0f);
    g.setColour(token("fader-linha"));
    g.fillRect(thumb.getX(), thumb.getY() + 3.0f, thumb.getWidth(), 1.0f);
    g.fillRect(thumb.getX(), thumb.getY() + 12.0f, thumb.getWidth(), 1.0f);
    g.setColour(token("gravacao"));
    g.fillRect(thumb.getX(), thumb.getY() + 7.0f, thumb.getWidth(), 2.0f);
    return fader;
}

void drawVisorDb(juce::Graphics& g, juce::Rectangle<float> area, double gainDb)
{
    g.setColour(token("visor"));
    g.fillRoundedRectangle(area, 2.0f);
    drawText(g, draw::dbLabel(gainDb, true) + " dB", area, fonts::number(17.0f, 500), token("visor-texto"),
             juce::Justification::centred);
}

juce::String panValue(double pan)
{
    const juce::String text = juce::String(std::fabs(pan), 2).replace(".", ",");
    return pan <= -0.005 ? draw::kMinus + text : text;
}

void drawTypeIcon(juce::Graphics& g, juce::Rectangle<float> box, const ChannelModel& ch, juce::Colour ink)
{
    const char* path = ch.group ? "M1.5 2h5l1.5 2h6.5v7h-13z"
                       : ch.midi ? "M2 2h5M8 6h6M3 10h6"
                                 : "M1.5 6v0.1M4.7 3v6M8 1v10M11.3 3.5v5M14.5 6v0.1";
    draw::drawSvg(g, box, 16.0f, 12.0f, draw::kStroke + draw::strokeWidth(1.6f),
                  std::string{"<path d=\""} + path + "\"/>", ink);
}
}  // namespace

void MixerStrips::paintTall(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    if (channels_.empty()) {
        const float width = area.getWidth() - kEmptyRight;
        float y = area.getCentreY() - 56.0f;
        drawText(g, "Nenhum canal ainda", {0.0f, y, width, 29.0f}, fonts::title(24.0f), token("texto"),
                 juce::Justification::centred);
        y += 39.0f;
        drawText(g, juce::String::fromUTF8("Cada faixa que você criar ganha um canal aqui."), {0.0f, y, width, 17.0f},
                 fonts::text(14.0f), token("texto-apoio"), juce::Justification::centred);
        y += 37.0f;
        const auto font = fonts::text(13.0f, 600);
        const juce::String audio = juce::String::fromUTF8("Faixa de áudio");
        const float audioW = font.getStringWidthFloat(audio) + 32.0f;
        const float midiW = font.getStringWidthFloat(juce::String{"Faixa MIDI"}) + 32.0f;
        const juce::Rectangle<float> first{(width - audioW - midiW - 8.0f) / 2.0f, y, audioW, 36.0f};
        const juce::Rectangle<float> second{first.getRight() + 8.0f, y, midiW, 36.0f};
        draw::drawKey(g, first, token("destaque"), false, 4.0f);
        drawText(g, audio, first, font, token("destaque-texto"), juce::Justification::centred);
        draw::drawKey(g, second, token("controle"), false, 4.0f);
        drawText(g, "Faixa MIDI", second, font, token("texto"), juce::Justification::centred);
        hits_.push_back({first, MixAct::addAudio, 0, 0.0});
        hits_.push_back({second, MixAct::addMidi, 0, 0.0});
        return;
    }
    float x = kStripPad;
    for (std::size_t i = 0; i < channels_.size(); ++i) {
        const auto& ch = channels_[i];
        // barra do grupo: sobre o canal do grupo e das faixas dele, emendada no vão entre eles
        const ChannelModel* owner = ch.group ? &ch : nullptr;
        for (std::size_t j = i; ch.child && owner == nullptr && j > 0; --j) {
            if (channels_[j - 1].group) {
                owner = &channels_[j - 1];
            }
        }
        if (owner != nullptr) {
            const bool joins = i + 1 < channels_.size() && channels_[i + 1].child;
            g.setColour(owner->tint.fio);
            g.fillRect(x, 0.0f, stripW_ + (joins ? kStripGap : 0.0f), kBarH);
        }
        paintTallStrip(g, {x, kCardTop, stripW_, area.getHeight() - kCardTop}, ch);
        x += stripW_ + kStripGap;
    }
}

void MixerStrips::paintTallStrip(juce::Graphics& g, juce::Rectangle<float> area, const ChannelModel& ch)
{
    juce::Path card;
    card.addRoundedRectangle(area, 4.0f);
    g.setColour(token("superficie-2"));
    g.fillPath(card);
    g.saveState();
    g.reduceClipRegion(card);

    const auto inner = area.reduced(2.0f);
    const bool silent = ch.muted || ch.outOfSolo;
    const auto muda = token("faixa-muda");
    const auto ink = ch.outOfSolo ? token("texto-apoio") : ch.muted ? token("texto-inverso") : ch.tint.ink;
    const auto head = inner.withHeight(kHeadH);
    g.setColour(ch.outOfSolo ? token("superficie") : ch.muted ? muda : ch.tint.bg);
    g.fillRect(head);
    if (!silent) {
        g.setColour(ch.tint.fio);
        g.drawRect(head, 1.0f);
    }
    if (ch.icon && !ch.group) {
        // ícone da faixa em 24 px (design FolhaIcoFaixa: Mixer em tela cheia)
        draw::drawSvg(g, {head.getX() + 7.0f, head.getY() + 3.0f, 24.0f, 24.0f}, 24.0f, 24.0f, draw::kStroke + draw::strokeWidth(1.6f),
                      std::string{daw::ui::trackIconBody(*ch.icon)}, ink);
    } else {
        drawTypeIcon(g, {head.getX() + 7.0f, head.getY() + 6.0f, 16.0f, 12.0f}, ch, ink);
    }
    if (ch.group) {
        const juce::Rectangle<float> chevron{head.getRight() - 26.0f, head.getY() + 2.0f, 22.0f, 18.0f};
        draw::drawSvg(g, chevron.withSizeKeepingCentre(13.0f, 13.0f), 16.0f, 16.0f, draw::kStroke + draw::strokeWidth(2.5f),
                      ch.shut ? "<path d=\"M5.5 3 10.5 8 5.5 13\"/>" : "<path d=\"M10.5 3 5.5 8 10.5 13\"/>", ink);
        hits_.push_back({chevron, MixAct::group, ch.id, 0.0});
    } else {
        drawText(g, juce::String(ch.number), {head.getX() + 26.0f, head.getY() + 5.0f, head.getWidth() - 33.0f, 14.0f},
                 fonts::text(12.0f, 700), ink, juce::Justification::centredRight);
    }
    drawText(g, ch.name, {head.getX() + 7.0f, head.getBottom() - 21.0f, head.getWidth() - 14.0f, 16.0f},
             fonts::text(13.0f, 700), ink, juce::Justification::centredLeft);

    // linha de estado: o mais importante vence
    const bool missing = std::any_of(ch.plugins.begin(), ch.plugins.end(),
                                     [](const juce::String& plugin) { return plugin.endsWith(kMissing); });
    const juce::Rectangle<float> status{inner.getX(), head.getBottom(), inner.getWidth(), kStatusH};
    const auto state = [&](const char* text, const char* fill, const char* colour) {
        g.setColour(token(fill));
        g.fillRect(status);
        drawText(g, text, status, fonts::text(11.0f, 600), token(colour), juce::Justification::centred);
    };
    if (clips(ch.peakDb)) {
        state("Clipou", "gravacao", "gravacao-texto");
    } else if (ch.outOfSolo) {
        state("Fora do solo", "superficie", "texto");
    } else if (ch.muted) {
        state("Mudo", "superficie", "texto");
    } else if (ch.solo) {
        state("Solo", "solo", "solo-texto");
    } else if (ch.armed) {
        state("Armado", "gravacao-fundo", "texto");
    } else if (missing) {
        state("Plugin ausente", "aviso-fundo", "aviso");
    }

    const float left = inner.getX() + 6.0f;
    const float width = inner.getWidth() - 12.0f;
    float y = status.getBottom() + 4.0f;

    // plugins: altura fixa de 15% da janela; o que passa fica cortado
    const float slotsH = std::clamp((static_cast<float>(getHeight()) + kAboveStrips) * 0.15f, 81.0f, 162.0f);
    g.saveState();
    g.reduceClipRegion(juce::Rectangle<float>{left, y, width, slotsH}.getSmallestIntegerContainer());
    // um espaço por efeito, depois os plugins e o "+"; o que não cabe vira "+N", que abre a lista
    constexpr float kRowStep = kSlotH + 3.0f;
    float slotY = y;
    if (ch.instrument.isNotEmpty()) {
        const juce::Rectangle<float> row{left, slotY, width, kSlotH};
        drawSlot(g, row, ch.instrument, 6.0f);
        hits_.push_back({row, MixAct::instrument, ch.id});
        slotY += kRowStep;
    }
    const int fits = std::max(1, static_cast<int>((slotsH + 3.0f - (slotY - y)) / kRowStep));
    const int total = static_cast<int>(ch.effects.size() + ch.plugins.size());
    const int shown = total < fits ? total : fits - 1;
    for (int i = 0; i < shown; ++i) {
        const juce::Rectangle<float> row{left, slotY, width, kSlotH};
        if (i < static_cast<int>(ch.effects.size())) {
            const auto& effect = ch.effects[static_cast<std::size_t>(i)];
            drawEffectSlot(g, row, effectTitle(effect), effect.enabled);
            hits_.push_back({row, MixAct::effect, ch.id, static_cast<double>(i), effect.id});
        } else {
            drawSlot(g, row, ch.plugins[static_cast<std::size_t>(i) - ch.effects.size()], 6.0f);
        }
        slotY += kRowStep;
    }
    juce::Rectangle<float> add{left, slotY, width, kSlotH};
    if (shown < total) {
        const auto more = add.removeFromLeft((width - 3.0f) / 2.0f);
        add.removeFromLeft(3.0f);
        drawEffectSlot(g, more, "+" + juce::String(total - shown), true);
        hits_.push_back({more, MixAct::effectList, ch.id});
    }
    g.setColour(token("campo"));
    g.fillRoundedRectangle(add, 2.0f);
    drawText(g, "+", add, fonts::text(14.0f), token("texto-apoio"), juce::Justification::centred);
    hits_.push_back({add, MixAct::effectAdd, ch.id});
    if (ch.group) {
        slotY += kRowStep;
        const juce::String inside = juce::String(ch.childCount) + (ch.childCount == 1 ? " faixa" : " faixas") +
                                    (ch.shut && ch.childCount > 0 ? ": " + ch.childNames : juce::String{});
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(12.0f));
        g.drawFittedText(inside, juce::Rectangle<float>{left + 2.0f, slotY + 2.0f, width - 4.0f, std::max(0.0f, y + slotsH - slotY - 2.0f)}
                                     .getSmallestIntegerContainer(),
                         juce::Justification::topLeft, 4, 1.0f);
    }
    g.restoreState();
    y += slotsH + kGap;

    const float panX = left + (width - kKnob - 50.0f) / 2.0f;
    const juce::Rectangle<float> knob{panX, y, kKnob, kKnob};
    drawPanKnob(g, knob, ch.pan, silent ? muda : ch.tint.fio);
    hits_.push_back({knob, MixAct::pan, ch.id, ch.pan});
    const juce::Rectangle<float> panBox{panX + kKnob + 6.0f, y + 8.0f, 44.0f, kVisorH};
    g.setColour(token("visor"));
    g.fillRoundedRectangle(panBox, 2.0f);
    drawText(g, panValue(ch.pan), panBox, fonts::number(17.0f, 500), token("visor-texto"), juce::Justification::centred);
    y += kKnob + kGap;

    const float half = (width - 4.0f) / 2.0f;
    drawText(g, juce::String::fromUTF8("Nível"), {left, y, half, 12.0f}, fonts::text(10.0f), token("texto-apoio"),
             juce::Justification::centred);
    drawText(g, clips(ch.peakDb) ? "Clip" : "Pico", {left + half + 4.0f, y, half, 12.0f}, fonts::text(10.0f),
             token("texto-apoio"), juce::Justification::centred);
    const juce::Rectangle<float> level{left, y + 15.0f, half, 24.0f};
    g.setColour(token("campo"));
    g.fillRoundedRectangle(level, 1.0f);
    drawText(g, valueOrDash(ch.levelDb), level, fonts::number(15.0f, 500), token("texto-apoio"),
             juce::Justification::centred);
    const juce::Rectangle<float> peak{left + half + 4.0f, y + 15.0f, half, 24.0f};
    drawPeakBox(g, peak, ch.peakDb, false);
    hits_.push_back({peak, MixAct::peak, ch.id, 0.0});
    y += kPeakBlockH + kGap;

    const float keysY = inner.getBottom() - 6.0f - kKeyH;
    const float visorY = keysY - kGap - kVisorH;
    const juce::Rectangle<float> faderArea{left, y, width, std::max(0.0f, visorY - kGap - y)};
    const auto fader = drawTallFader(g, faderArea, left + kScaleW + 5.0f, width - kScaleW - 5.0f - 5.0f - 18.0f, ch.gainDb);
    hits_.push_back({fader.expanded(6.0f, 0.0f), MixAct::fader, ch.id, ch.gainDb});
    drawMeterPair(g, {faderArea.getRight() - 18.0f, y, 18.0f, std::max(0.0f, faderArea.getHeight() - kFaderPadBottom)}, 8.0f,
                  ch.levelDb, ch.peakDb, 6.0f);
    drawVisorDb(g, {left, visorY, width, kVisorH}, ch.gainDb);

    const int keys = ch.group ? 2 : 3;
    const float keyW = (width - 3.0f * static_cast<float>(keys - 1)) / static_cast<float>(keys);
    const auto keyArea = [&](int index) {
        return juce::Rectangle<float>{left + static_cast<float>(index) * (keyW + 3.0f), keysY, keyW, kKeyH};
    };
    const auto key = [&](int index, const char* label, bool on, const char* fill, const char* colour, MixAct act) {
        draw::drawKey(g, keyArea(index), token(on ? fill : "controle"), on, 2.0f);
        drawText(g, label, keyArea(index), fonts::text(12.0f, 700), token(on ? colour : "texto"), juce::Justification::centred);
        hits_.push_back({keyArea(index), act, ch.id, 0.0});
    };
    key(0, "M", ch.muted, "mute", "mute-texto", MixAct::mute);
    key(1, "S", ch.solo, "solo", "solo-texto", MixAct::solo);
    if (!ch.group) {
        drawArm(g, keyArea(2), ch.armed, ch.canArm);
        if (ch.canArm) {
            hits_.push_back({keyArea(2), MixAct::arm, ch.id, 0.0});
        }
    }
    g.restoreState();

    if (ch.selected) {
        g.setColour(token("selecao"));
        g.drawRoundedRectangle(area.reduced(1.0f), 4.0f, 2.0f);
    }
}

void MixerMaster::paintTall(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    juce::Path card;
    card.addRoundedRectangle(area, 4.0f);
    g.setColour(token("controle"));
    g.fillPath(card);
    g.saveState();
    g.reduceClipRegion(card);

    const auto head = area.withHeight(kHeadH);
    g.setColour(token("texto"));
    g.fillRect(head);
    drawText(g, "Master", head.withTrimmedLeft(10.0f), fonts::text(15.0f, 700), token("texto-inverso"),
             juce::Justification::centredLeft);

    const float left = area.getX() + 10.0f;
    const float width = area.getWidth() - 20.0f;
    const float top = head.getBottom() + 12.0f;
    const juce::Rectangle<float> peak{left, top, width, 24.0f};
    drawPeakBox(g, peak, master_.peakDb, true);
    hits_.push_back({peak, MixAct::peak, master_.id, 0.0});
    drawLevel(g, {left, top + 30.0f, width, 20.0f}, master_.levelDb);

    const float visorY = area.getBottom() - 10.0f - kVisorH;
    const float faderTop = top + 56.0f;
    const juce::Rectangle<float> faderArea{left, faderTop, width, std::max(0.0f, visorY - 6.0f - faderTop)};
    const float meterW = 2.0f * 13.0f + 2.0f;
    const auto fader = drawTallFader(g, faderArea, left + kScaleW + 8.0f, width - kScaleW - 16.0f - meterW, master_.gainDb);
    hits_.push_back({fader.expanded(6.0f, 0.0f), MixAct::fader, master_.id, master_.gainDb});
    drawMeterPair(g, {faderArea.getRight() - meterW, faderTop, meterW, std::max(0.0f, faderArea.getHeight() - kFaderPadBottom)},
                  13.0f, master_.levelDb, master_.peakDb, 6.0f);
    drawVisorDb(g, {left, visorY, width, kVisorH}, master_.gainDb);
    g.restoreState();
}
}  // namespace daw::ui::mixer
