#include "ui/timeline/TimelineBody.h"

#include "core/Beats.h"
#include "core/GainDb.h"
#include "core/Pan.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace daw::ui {
using namespace draw;

namespace {
const char* kChevronDown = "<path d=\"M3 5.5 8 10.5 13 5.5\"/>";
const char* kChevronRight = "<path d=\"M5.5 3 10.5 8 5.5 13\"/>";
const char* kFolder = "<path d=\"M1.5 2h5l1.5 2h6.5v7h-13z\"/>";
const char* kAudioIcon = "<path d=\"M1.5 6v0M4.7 3v6M8 1v10M11.3 3.5v5M14.5 6v0\"/>";
const char* kMidiIcon = "<path d=\"M2 2h5M8 6h6M3 10h6\"/>";
const char* kDots = "<circle cx=\"2\" cy=\"2\" r=\"1.6\"/><circle cx=\"7\" cy=\"2\" r=\"1.6\"/><circle cx=\"12\" cy=\"2\" r=\"1.6\"/>";
constexpr float kFaderX = 131.0f;
constexpr float kFaderW = 65.0f;
}  // namespace

TimelineBody::TimelineBody(TimelineView& view) : view_(view) {}

float TimelineBody::barX(double bars) const
{
    const float areaWidth = static_cast<float>(getWidth()) - kHeaderW;
    return kHeaderW + static_cast<float>(bars) / kBars * areaWidth;
}

void TimelineBody::paint(juce::Graphics& g)
{
    hits_.clear();
    const float width = static_cast<float>(getWidth());
    const float height = static_cast<float>(getHeight());
    g.fillAll(token("fundo"));

    if (view_.loopOn()) {
        g.setColour(token("loop-fundo"));
        g.fillRect(barX(view_.loopFromBars()), 0.0f, barX(view_.loopToBars()) - barX(view_.loopFromBars()), height);
    }
    g.setColour(token("grade"));
    for (int bar = 1; bar <= 31; ++bar) {
        if (bar % 4 != 0) {
            g.fillRect(barX(bar), 0.0f, 1.0f, height);
        }
    }
    g.setColour(token("grade-forte"));
    for (int bar = 4; bar <= 28; bar += 4) {
        g.fillRect(barX(bar), 0.0f, 1.0f, height);
    }

    const auto& rows = view_.rows();
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const float top = view_.rowTop(index);
        const float rowHeight = rows[index].shown;
        if (rowHeight < 1.0f) {
            continue;
        }
        paintRow(g, rows[index], index, top, rowHeight, width);
    }

    if (rows.empty()) {
        paintEmpty(g, width);
    }

    g.setColour(token("cursor"));
    g.fillRect(barX(view_.cursorBars()) - 1.0f, 0.0f, 2.0f, height);
}

void TimelineBody::paintEmpty(juce::Graphics& g, float width)
{
    // cartão "Projeto vazio" centrado na área das faixas (mockup EstadoVazio)
    const float areaX = kHeaderW;
    const float areaW = width - kHeaderW;
    const float cardW = 420.0f;
    const float cardH = 150.0f;
    const float cardX = areaX + (areaW - cardW) / 2.0f;
    const float cardY = (static_cast<float>(getHeight()) - cardH) / 2.0f;
    g.setColour(token("fundo"));
    g.fillRoundedRectangle(juce::Rectangle<float>{cardX, cardY, cardW, cardH}, 6.0f);
    drawText(g, "Projeto vazio", {cardX, cardY + 24.0f, cardW, 30.0f}, fonts::text(24.0f, 800), token("texto"),
             juce::Justification::centred);
    drawText(g, "Crie uma faixa ou importe um \xc3\xa1udio para come\xc3\xa7" "ar.", {cardX, cardY + 58.0f, cardW, 20.0f},
             fonts::text(14.0f, 400), token("texto-apoio"), juce::Justification::centred);

    const auto font = fonts::text(13.0f, 600);
    struct Button {
        juce::String label;
        bool primary;
        juce::Rectangle<float>* slot;
        Act act;
    };
    const float buttonW = 128.0f;
    const float gap = 8.0f;
    const float total = 3.0f * buttonW + 2.0f * gap;
    float x = cardX + (cardW - total) / 2.0f;
    emptyFaixa_ = emptyMidi_ = emptyImport_ = {};
    const std::array<Button, 3> buttons{{{"Faixa de \xc3\xa1udio", true, &emptyFaixa_, Act::emptyFaixa},
                                         {"Faixa MIDI", false, &emptyMidi_, Act::emptyMidi},
                                         {"Importar \xc3\xa1udio", false, &emptyImport_, Act::emptyImport}}};
    for (const auto& button : buttons) {
        const juce::Rectangle<float> area{x, cardY + 96.0f, buttonW, 36.0f};
        *button.slot = area;
        g.setColour(button.primary ? token("destaque") : token("controle"));
        g.fillRoundedRectangle(area, 4.0f);
        drawText(g, button.label, area, font, button.primary ? token("destaque-texto") : token("texto"), juce::Justification::centred);
        hits_.push_back({area, button.act, 0, 0});
        x += buttonW + gap;
    }
}

void TimelineBody::paintRow(juce::Graphics& g, const TimelineView::RowPaint& row, std::size_t index, float top, float height,
                            float width)
{
    using RowPaint = TimelineView::RowPaint;
    const bool group = row.type == TimelineView::RowType::group;
    const bool compact = !group && row.collapsed;  // faixa recolhida: só o cabeçalho e os clipes
    const float shift = row.child ? kSpine : 0.0f;
    const float rowH = view_.linha();
    const auto text = token("texto");
    const auto apoio = token("texto-apoio");
    const auto borda = token("borda");
    const auto muted = row.muted;

    juce::Colour trackFio = row.tint.fio;
    if (row.group) {
        for (const auto& other : view_.rows()) {
            if (other.id == *row.group) {
                trackFio = other.tint.fio;
            }
        }
    }

    g.saveState();
    g.reduceClipRegion(juce::Rectangle<int>{0, static_cast<int>(top), static_cast<int>(width), static_cast<int>(std::ceil(height))});

    // fundo do cabeçalho
    const auto headBg = row.selected ? token("controle") : row.armed && !group ? token("gravacao-fundo")
                        : group              ? token("superficie-2")
                                             : token("superficie");
    g.setColour(headBg);
    g.fillRect(0.0f, top, kHeaderW, height);
    g.setColour(borda);
    g.fillRect(kHeaderW - 1.0f, top, 1.0f, height);

    // recuo do grupo: trilho vertical e ramo horizontal
    if (row.child) {
        g.setColour(trackFio);
        const float trilhoBottom = row.lastChild ? top + height * 0.5f : top + height + 2.0f;
        g.fillRect(10.0f, top - 1.0f, 3.0f, trilhoBottom - top + 1.0f);
        g.fillRect(10.0f, top + height * 0.5f - 1.5f, kSpine - 10.0f, 3.0f);
    }

    // coluna da cor: número (ou pasta de grupo) e ícone
    const juce::Colour colourBg = muted ? token("faixa-muda") : row.tint.bg;
    const juce::Colour ink = muted ? token("texto-inverso") : row.tint.ink;
    const juce::Colour fio = muted ? token("faixa-muda") : row.tint.fio;
    g.setColour(colourBg);
    g.fillRect(shift, top, kColourW, height);
    g.setColour(fio);
    g.drawRect(juce::Rectangle<float>{shift, top, kColourW, height}, 1.0f);
    if (!compact) {
        if (group) {
            drawSvg(g, {shift + 9.0f, top + 50.0f, 16.0f, 16.0f}, 16.0f, 16.0f, kStroke + strokeWidth(1.5f), kFolder, ink);
        } else {
            drawText(g, juce::String(row.number), {shift, top + 28.4f, kColourW, 19.2f}, fonts::text(16.0f, 700), ink,
                     juce::Justification::centred);
            drawSvg(g, {shift + 9.0f, top + 53.6f, 16.0f, 12.0f}, 16.0f, 12.0f, kStroke + strokeWidth(1.6f),
                    row.kind == TrackKind::midi ? kMidiIcon : kAudioIcon, ink);
        }
    }
    hits_.push_back({{shift, top, kColourW, height}, Act::colour, row.id, 0});
    if (group) {
        hits_.back().act = Act::colour;
    }

    // linha 1: recolher, nome, entrada, menu
    const bool open = !row.collapsed;
    if (group) {
        // grupo: a seta fica na coluna da cor, como no mockup
        drawSvg(g, {shift + 10.0f, top + 6.0f, 14.0f, 14.0f}, 16.0f, 16.0f, kStroke + strokeWidth(2.5f),
                open ? kChevronDown : kChevronRight, ink);
        hits_.push_back({{shift, top, kColourW, 30.0f}, Act::groupChevron, row.id, 0});
    } else {
        drawSvg(g, {shift + 42.0f, top + 9.0f, 12.0f, 12.0f}, 16.0f, 16.0f, kStroke + strokeWidth(2.4f),
                open ? kChevronDown : kChevronRight, apoio);
        hits_.push_back({{shift + 38.0f, top + 4.0f, 20.0f, 22.0f}, Act::trackChevron, row.id, 0});
    }

    const float nameX = shift + 62.0f;
    const float nameW = group ? 120.0f : 110.0f;
    drawText(g, row.name, {nameX, top + 4.0f, nameW, 22.0f}, fonts::text(14.0f, 600), text, juce::Justification::centredLeft);
    if (group) {
        const float after = nameX + std::min(nameW, fonts::text(14.0f, 600).getStringWidthFloat(row.name)) + 6.0f;
        drawText(g, juce::String(row.childCount) + " faixas", {after, top + 4.0f, 80.0f, 22.0f}, fonts::text(11.0f, 500),
                 apoio, juce::Justification::centredLeft);
    }
    hits_.push_back({{nameX, top + 4.0f, nameW, 22.0f}, Act::name, row.id, 0});
    if (!group) {
        const juce::Rectangle<float> entry{176.0f, top + 4.0f, 80.0f, 22.0f};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(entry, 1.0f);
        g.setColour(borda);
        g.drawRoundedRectangle(entry.reduced(0.5f), 1.0f, 1.0f);
        drawText(g, row.hasInput ? row.input : juce::String::fromUTF8("Sem ent."), {183.0f, top + 4.0f, 52.0f, 22.0f},
                 fonts::text(12.0f, 500), row.hasInput ? text : apoio, juce::Justification::centredLeft);
        drawSvg(g, {240.0f, top + 10.0f, 10.0f, 10.0f}, 10.0f, 10.0f, kStroke + strokeWidth(1.6f), "<path d=\"M2 3.5 5 6.5 8 3.5\"/>", apoio);
        hits_.push_back({entry, Act::input, row.id, 0});
    }
    const juce::Rectangle<float> menuButton{260.0f, top + 4.0f, 24.0f, 22.0f};
    g.setColour(token("controle"));
    g.fillRoundedRectangle(menuButton, 2.0f);
    drawSvg(g, {265.0f, top + 13.0f, 14.0f, 4.0f}, 14.0f, 4.0f, "fill=\"currentColor\"", kDots, text);
    hits_.push_back({menuButton, Act::menu, row.id, 0});

    if (!compact) {
        // linha 2: M, S, R, fader, dB e pan
        const float y2 = top + 30.0f;
        const juce::Rectangle<float> mButton{38.0f + shift, y2, 24.0f, 22.0f};
        g.setColour(muted ? token("mute") : token("controle"));
        g.fillRoundedRectangle(mButton, 3.0f);
        drawText(g, "M", mButton, fonts::text(12.0f, 700), muted ? token("mute-texto") : text, juce::Justification::centred);
        hits_.push_back({mButton, Act::mute, row.id, 0});

        const juce::Rectangle<float> sButton{66.0f + shift, y2, 24.0f, 22.0f};
        g.setColour(row.solo ? token("ligado") : token("controle"));
        g.fillRoundedRectangle(sButton, 3.0f);
        drawText(g, "S", sButton, fonts::text(12.0f, 700), row.solo ? token("ligado-texto") : text, juce::Justification::centred);
        hits_.push_back({sButton, Act::solo, row.id, 0});

        if (!group) {
            const juce::Rectangle<float> rButton{94.0f + shift, y2, 24.0f, 22.0f};
            g.setColour(row.armed ? token("gravacao") : token("controle"));
            g.fillRoundedRectangle(rButton, 3.0f);
            drawSvg(g, {rButton.getX() + 7.0f, y2 + 6.0f, 10.0f, 10.0f}, 10.0f, 10.0f, "fill=\"currentColor\"",
                    "<circle cx=\"5\" cy=\"5\" r=\"4.5\"/>", row.armed ? token("gravacao-texto") : apoio);
            hits_.push_back({rButton, Act::arm, row.id, 0});
        }

        // fader: trilha, marca de 0 dB (70,8%) e polegar com a linha de gravação
        const float faderX = kFaderX + shift;
        const float faderW = kFaderW - shift;
        g.setColour(token("campo"));
        g.fillRect(faderX, y2 + 9.0f, faderW, 4.0f);
        g.setColour(token("texto-desabilitado"));
        g.fillRect(faderX + 0.708f * faderW - 0.5f, y2 + 4.0f, 1.0f, 14.0f);
        const float position = static_cast<float>(std::clamp(std::pow(10.0, (row.gainDb - 6.0) / 40.0), 0.0, 1.0));
        const float thumbX = faderX + position * faderW;
        g.setColour(token("fader"));
        g.fillRoundedRectangle(juce::Rectangle<float>{thumbX - 6.0f, y2 + 2.0f, 12.0f, 18.0f}, 1.0f);
        g.setColour(token("gravacao"));
        g.fillRect(thumbX - 1.0f, y2 + 2.0f, 2.0f, 18.0f);
        hits_.push_back({{faderX, y2, faderW, 22.0f}, Act::fader, row.id, 0});

        const juce::Rectangle<float> dbBox{206.0f, y2, 45.0f, 22.0f};
        g.setColour(token("visor"));
        g.fillRoundedRectangle(dbBox, 2.0f);
        drawText(g, dbLabel(row.gainDb, true), dbBox, fonts::number(16.0f, 500), token("visor-texto"), juce::Justification::centred);

        // pan: arco do centro até o valor, bolinha e ponteiro (geometria do design, em 34 unidades)
        const double p = row.pan * 100.0;
        const float scale = 26.0f / 34.0f;
        const double angle = (p * 1.35 - 90.0) * juce::MathConstants<double>::pi / 180.0;
        g.saveState();
        g.addTransform(juce::AffineTransform::scale(scale).translated(258.0f, y2 - 2.0f));
        if (p != 0.0) {
            const auto from = p > 0.0 ? -juce::MathConstants<float>::halfPi : static_cast<float>(angle);
            const auto to = p > 0.0 ? static_cast<float>(angle) : -juce::MathConstants<float>::halfPi;
            juce::Path arc;
            arc.addCentredArc(17.0f, 17.0f, 14.0f, 14.0f, 0.0f, from, to, true);
            g.setColour(muted ? token("faixa-muda") : row.tint.fio);
            g.strokePath(arc, juce::PathStrokeType{3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
        }
        g.setColour(token("controle-ativo"));
        g.fillEllipse(6.5f, 6.5f, 21.0f, 21.0f);
        g.setColour(token("campo"));
        g.drawEllipse(6.5f, 6.5f, 21.0f, 21.0f, 2.0f);
        juce::Path hand;
        hand.startNewSubPath(17.0f, 17.0f);
        hand.lineTo(static_cast<float>(17.0 + 9.0 * std::cos(angle)), static_cast<float>(17.0 + 9.0 * std::sin(angle)));
        g.setColour(text);
        g.strokePath(hand, juce::PathStrokeType{3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
        g.restoreState();
        hits_.push_back({{258.0f, y2 - 2.0f, 26.0f, 26.0f}, Act::pan, row.id, 0});

        // linha 3: dispositivo e automação (sem backend de automação: só aparência, desabilitado)
        const float y3 = top + 56.0f;
        const juce::Rectangle<float> device{38.0f + shift, y3, 121.0f - shift, 22.0f};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(device, 1.0f);
        g.setColour(borda);
        g.drawRoundedRectangle(device.reduced(0.5f), 1.0f, 1.0f);
        drawText(g, group ? juce::String{"Mixer"} : juce::String{"Mixer"}, {device.getX() + 7.0f, y3, device.getWidth() - 20.0f, 22.0f},
                 fonts::text(12.0f, 500), text, juce::Justification::centredLeft);
        const juce::Rectangle<float> automation{163.0f, y3, 121.0f, 22.0f};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(automation, 1.0f);
        g.setColour(borda);
        g.drawRoundedRectangle(automation.reduced(0.5f), 1.0f, 1.0f);
        drawText(g, juce::String::fromUTF8("Sem automa\xc3\xa7\xc3\xa3o"), {170.0f, y3, 100.0f, 22.0f}, fonts::text(12.0f, 500),
                 apoio, juce::Justification::centredLeft);

        // medidor: pico (zera ao clicar; duplo clique zera todos), duas colunas e nível
        {
            const double peakHeight = heightOfDb(row.level.peakDb);
            const double levelHeight = heightOfDb(row.level.levelDb);
            const bool clip = peakHeight > 70.8;
            const juce::Rectangle<float> peakArea{kMeterColX, top + 4.0f, 45.0f, 20.0f};
            g.setColour(clip ? token("gravacao") : token("visor"));
            g.fillRoundedRectangle(peakArea, 1.0f);
            g.setColour(clip ? token("gravacao-texto") : borda);
            g.drawRoundedRectangle(peakArea.reduced(0.5f), 1.0f, 1.0f);
            drawText(g, dbLabel(row.level.peakDb), peakArea, fonts::number(15.0f, 500),
                     clip ? token("gravacao-texto") : token("visor-texto"), juce::Justification::centred);
            hits_.push_back({peakArea, Act::peak, row.id, 0});

            const float barTop = top + 33.0f;
            const float barHeight = 40.0f;
            const float barBottom = barTop + barHeight;
            for (const float columnX : {303.5f, 313.5f}) {
                g.setColour(clip ? token("medidor-pico") : token("medidor-fundo"));
                g.fillRoundedRectangle(juce::Rectangle<float>{columnX, top + 27.0f, 8.0f, 4.0f}, 1.0f);
                g.setColour(token("medidor-fundo"));
                g.fillRoundedRectangle(juce::Rectangle<float>{columnX, barTop, 8.0f, barHeight}, 1.0f);
                g.setColour(token("medidor"));
                g.fillRect(columnX, barBottom - 0.501f * barHeight, 8.0f, 0.501f * barHeight);
                g.setColour(token("medidor-alto"));
                g.fillRect(columnX, barBottom - 0.708f * barHeight, 8.0f, 0.207f * barHeight);
                g.setColour(token("medidor-pico"));
                g.fillRect(columnX, barTop, 8.0f, barBottom - 0.708f * barHeight - barTop);
                const float covered = barHeight * static_cast<float>(1.0 - std::clamp(levelHeight, 0.0, 100.0) / 100.0);
                g.setColour(token("medidor-fundo"));
                g.fillRect(columnX, barTop, 8.0f, covered);
                const float peakY = barBottom - static_cast<float>(std::min(97.0, peakHeight) / 100.0) * barHeight;
                if (peakHeight > 0.0) {
                    g.setColour(text);
                    g.fillRect(columnX, peakY - 3.0f, 8.0f, 3.0f);
                }
                g.setColour(token("medidor-fundo"));
                for (float d = 3.0f; d < barHeight; d += 5.0f) {
                    g.fillRect(columnX, barBottom - d - 2.0f, 8.0f, 2.0f);
                }
            }
            drawText(g, dbLabel(row.level.levelDb), {kMeterColX, top + 76.0f, kMeterColW - 5.0f, 15.0f}, fonts::number(15.0f, 500),
                     apoio, juce::Justification::centred);
        }
    }

    // clipes da faixa, ou o resumo do grupo
    if (group) {
        if (!row.collapsed) {
            g.setColour(row.tint.fio);
            g.fillRect(barX(0.0), top + height * 0.44f, barX(30.0) - barX(0.0), height * 0.12f);
        } else {
            for (const auto& clip : row.summary) {
                const float x0 = barX(clip.startBars);
                const float x1 = barX(clip.startBars + clip.lengthBars);
                g.setColour(clip.tint.bg);
                g.fillRect(x0, top + height * (0.10f + static_cast<float>(clip.lane) * 0.275f), x1 - x0, height * 0.24f);
            }
        }
    }
    for (const auto& clip : row.clips) {
        if (dragClip_ == clip.id) {
            continue;  // desenhado no arrasto, abaixo
        }
        paintClip(g, clip, row.id, top, height, 0.0f, compact, trackFio);
    }
    if (dragClip_ != 0 && row.id == dragClipTrack_ && dragClipTrack_ != 0) {
        for (const auto& clip : row.clips) {
            if (clip.id == dragClip_) {
                paintClip(g, clip, row.id, top, height, static_cast<float>(dragOffsetBars_), compact, trackFio);
            }
        }
    }

    g.restoreState();
    g.setColour(token("borda-fina"));
    g.fillRect(0.0f, top + height - 1.0f, width, 1.0f);
    (void)index;
    (void)rowH;
}

void TimelineBody::paintClip(juce::Graphics& g, const TimelineView::ClipPaint& clip, Id track, float top, float height,
                             float offsetBars, bool compact, const juce::Colour& trackFio)
{
    (void)trackFio;
    const float x0 = barX(clip.startBars + offsetBars);
    const float x1 = barX(clip.startBars + clip.lengthBars + offsetBars) - 2.0f;
    const float boxTop = top + (compact ? 3.0f : 4.0f);
    const float boxH = compact ? height - 6.0f : std::min(height - 9.0f, view_.linha() - 9.0f);
    const juce::Rectangle<float> box{x0, boxTop, x1 - x0, boxH};
    const auto clipBg = clip.muted ? token("clipe-mudo") : clip.tint.bg;
    const auto clipInk = clip.muted ? token("clipe-mudo-texto") : clip.tint.ink;
    const auto clipEdge = clip.muted ? token("clipe-mudo") : clip.tint.fio;
    g.setColour(clipBg);
    g.fillRoundedRectangle(box, 3.0f);
    g.saveState();
    g.reduceClipRegion(box.toNearestInt());
    g.setColour(clipEdge);
    g.drawRoundedRectangle(box.reduced(1.0f), 3.0f, 2.0f);
    if (!compact && boxH > 40.0f) {
        drawText(g, clip.name, {x0 + 9.0f, boxTop + 3.0f, box.getWidth() - 18.0f, 13.2f}, fonts::text(11.0f, 600), clipInk,
                 juce::Justification::centredLeft);
        g.setColour(clipInk);
        g.fillRect(x0 + 2.0f, boxTop + 20.2f, box.getWidth() - 4.0f, 1.0f);
        const juce::Rectangle<float> shapeArea{x0 + 2.0f, boxTop + 22.2f, box.getWidth() - 4.0f, boxH - 24.2f};
        const auto transform = juce::AffineTransform::scale(shapeArea.getWidth() / clip.shape.width, shapeArea.getHeight() / 100.0f)
                                   .translated(shapeArea.getX(), shapeArea.getY());
        g.setColour(clipInk);
        g.fillPath(clip.shape.path, transform);
    }
    if (clip.selected) {
        g.setColour(token("selecao"));
        g.drawRect(box, 2.0f);
    }
    g.restoreState();
    hits_.push_back({box, Act::clip, track, clip.id});
}

const TimelineBody::Hit* TimelineBody::hitAt(juce::Point<float> at) const
{
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (it->area.contains(at)) {
            return &*it;
        }
    }
    return nullptr;
}

void TimelineBody::mouseDown(const juce::MouseEvent& e)
{
    if (view_.overlayOpen()) {
        view_.closeOverlay();
    }
    const auto* hit = hitAt(e.position);
    if (hit == nullptr) {
        return;
    }
    const Hit found = *hit;
    auto& backend = view_.backend();
    const auto* row = [&]() -> const TimelineView::RowPaint* {
        for (const auto& candidate : view_.rows()) {
            if (candidate.id == found.row) {
                return &candidate;
            }
        }
        return nullptr;
    }();

    switch (found.act) {
        case Act::emptyFaixa:
            view_.addTrack(TrackKind::audio);
            return;
        case Act::emptyMidi:
            view_.addTrack(TrackKind::midi);
            return;
        case Act::emptyImport:
            view_.importAudio();
            return;
        case Act::clip:
            view_.selectClip(found.clip);
            if (e.mods.isPopupMenu()) {
                view_.openOverlay(TimelineView::Overlay::clipMenu, found.clip);
                return;
            }
            dragging_ = true;
            dragAct_ = Act::clip;
            dragClip_ = found.clip;
            dragClipTrack_ = found.row;
            dragStartX_ = e.position.x;
            dragMoved_ = false;
            dragOffsetBars_ = 0.0;
            for (const auto& candidate : view_.rows()) {
                for (const auto& clip : candidate.clips) {
                    if (clip.id == found.clip) {
                        dragClipStart_ = clip.startBars;
                        dragClipTrack_ = candidate.id;
                    }
                }
            }
            return;
        default:
            break;
    }
    if (row == nullptr) {
        return;
    }
    const Id id = row->id;
    switch (found.act) {
        case Act::mute:
            backend.mixer().setMute(id, !row->muted);
            break;
        case Act::solo:
            backend.mixer().setSolo(id, !row->solo);
            break;
        case Act::arm:
            backend.tracks().arm(id, !row->armed);
            break;
        case Act::peak:
            backend.levels().resetPeak(id);
            break;
        case Act::trackChevron:
            view_.toggleTrackCollapsed(id);
            return;
        case Act::groupChevron:
            view_.toggleGroupCollapsed(id);
            return;
        case Act::input:
            view_.openOverlay(TimelineView::Overlay::inputMenu, id);
            return;
        case Act::menu:
            view_.openOverlay(row->type == TimelineView::RowType::group ? TimelineView::Overlay::groupMenu
                                                                        : TimelineView::Overlay::trackMenu,
                              id);
            return;
        case Act::colour:
            view_.openOverlay(TimelineView::Overlay::colourTrack, id);
            return;
        case Act::name:
            view_.selectRow(id);
            return;
        case Act::fader:
            dragging_ = true;
            dragAct_ = Act::fader;
            dragRow_ = id;
            break;
        case Act::pan:
            dragging_ = true;
            dragAct_ = Act::pan;
            dragRow_ = id;
            dragStartY_ = e.position.y;
            dragStartValue_ = row->pan;
            break;
        default:
            break;
    }
    if (dragging_ && dragAct_ == Act::fader) {
        dragStartX_ = e.position.x;
    }
    view_.refresh();
}

void TimelineBody::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging_) {
        return;
    }
    auto& backend = view_.backend();
    if (dragAct_ == Act::fader) {
        const auto* row = [&]() -> const TimelineView::RowPaint* {
            for (const auto& candidate : view_.rows()) {
                if (candidate.id == dragRow_) {
                    return &candidate;
                }
            }
            return nullptr;
        }();
        const float faderX = kFaderX + (row != nullptr && row->child ? kSpine : 0.0f);
        const float faderW = kFaderW - (row != nullptr && row->child ? kSpine : 0.0f);
        const double position = std::clamp((static_cast<double>(e.position.x) - faderX) / faderW, 0.0, 1.0);
        const double db = position <= 0.0 ? -100.0 : std::clamp(40.0 * std::log10(position) + 6.0, -100.0, 6.0);
        if (const auto gain = GainDb::from(db)) {
            backend.mixer().setGain(dragRow_, *gain);
        }
        view_.refresh();
    } else if (dragAct_ == Act::pan) {
        const double pan = std::clamp(dragStartValue_ + (static_cast<double>(dragStartY_) - e.position.y) / 100.0, -1.0, 1.0);
        if (const auto value = Pan::from(pan)) {
            backend.mixer().setPan(dragRow_, *value);
        }
        view_.refresh();
    } else if (dragAct_ == Act::clip) {
        const float areaWidth = static_cast<float>(getWidth()) - kHeaderW;
        const double deltaBars = (static_cast<double>(e.position.x) - dragStartX_) / areaWidth * kBars;
        if (std::abs(deltaBars) >= 0.5) {
            dragMoved_ = true;
        }
        const double target = std::max(0.0, std::round(dragClipStart_ + deltaBars));
        dragOffsetBars_ = target - dragClipStart_;
        repaint();
    }
}

void TimelineBody::mouseUp(const juce::MouseEvent& e)
{
    if (!dragging_) {
        return;
    }
    const auto act = dragAct_;
    dragging_ = false;
    if (act == Act::clip) {
        const Id clip = dragClip_;
        dragClip_ = 0;
        if (dragMoved_) {
            // faixa de destino: a que estiver sob o ponteiro, se for do mesmo tipo
            Id target = dragClipTrack_;
            const auto& rows = view_.rows();
            for (std::size_t index = 0; index < rows.size(); ++index) {
                const float top = view_.rowTop(index);
                if (e.position.y >= top && e.position.y < top + rows[index].shown && rows[index].type == TimelineView::RowType::track) {
                    target = rows[index].id;
                }
            }
            view_.moveClip(clip, target, dragClipStart_ + dragOffsetBars_);
        }
        dragOffsetBars_ = 0.0;
        dragMoved_ = false;
        repaint();
        return;
    }
    dragRow_ = 0;
}

void TimelineBody::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto* hit = hitAt(e.position);
    if (hit == nullptr) {
        return;
    }
    if (hit->act == Act::name) {
        view_.beginRename(hit->row);
    } else if (hit->act == Act::peak) {
        for (const auto& row : view_.rows()) {
            view_.backend().levels().resetPeak(row.id);
        }
        view_.refresh();
    }
}
}  // namespace daw::ui
