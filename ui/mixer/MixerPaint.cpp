#include "ui/mixer/MixerPaint.h"

#include "ui/fx/FxModel.h"

#include "core/GainDb.h"
#include "core/Pan.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/widgets/LevelMeter.h"

#include <algorithm>
#include <cmath>

namespace daw::ui::mixer {
using draw::drawText;
using draw::heightOfDb;

namespace {
constexpr float kFaderTrackW = 4.0f;
constexpr float kMarkHeight = 0.708f;  // 0 dB
constexpr double kPanSweep = 135.0;    // graus para cada lado (pan -1 a 1)

double clamp01(double value)
{
    return std::clamp(value, 0.0, 1.0);
}

bool clipping(std::optional<double> peakDb)
{
    return peakDb && heightOfDb(*peakDb) > 70.8;
}
}  // namespace

void drawFader(juce::Graphics& g, juce::Rectangle<float> area, double gainDb, float thumbW, bool mark)
{
    const float cx = area.getCentreX();
    g.setColour(token("campo"));
    g.fillRoundedRectangle({cx - kFaderTrackW / 2.0f, area.getY(), kFaderTrackW, area.getHeight()}, 2.0f);
    if (mark) {
        g.setColour(token("texto-desabilitado"));
        g.fillRect(area.getX() + 4.0f, area.getBottom() - kMarkHeight * area.getHeight(), area.getWidth() - 8.0f, 1.0f);
    }
    const auto position = static_cast<float>(clamp01(heightOfDb(gainDb) / 100.0));
    const float centreY = area.getBottom() - position * area.getHeight();
    const juce::Rectangle<float> thumb{cx - thumbW / 2.0f, centreY - 8.0f, thumbW, 16.0f};
    g.setColour(token("fader"));
    g.fillRoundedRectangle(thumb, 2.0f);
    g.setColour(token("fader-linha"));
    g.fillRect(thumb.getX(), thumb.getY() + 3.0f, thumb.getWidth(), 1.0f);
    g.fillRect(thumb.getX(), thumb.getY() + 12.0f, thumb.getWidth(), 1.0f);
    g.setColour(token("gravacao"));
    g.fillRect(thumb.getX(), thumb.getY() + 7.0f, thumb.getWidth(), 2.0f);
}

void drawPeak(juce::Graphics& g, juce::Rectangle<float> area, std::optional<double> peakDb)
{
    const bool clip = clipping(peakDb);
    g.setColour(token(clip ? "gravacao" : "visor"));
    g.fillRoundedRectangle(area, 1.0f);
    g.setColour(token(clip ? "gravacao-texto" : "borda"));
    g.drawRoundedRectangle(area.reduced(0.5f), 1.0f, 1.0f);
    const auto ink = token(clip ? "gravacao-texto" : "visor-texto");
    float left = area.getX() + 4.0f;
    if (clip) {
        draw::drawSvg(g, {left, area.getCentreY() - 5.5f, 11.0f, 11.0f}, 12.0f, 12.0f, "fill=\"currentColor\"",
                "<path d=\"M6 .6 11.7 11H.3zM5.3 4v3.6h1.4V4zM5.3 8.5v1.4h1.4V8.5z\" fill-rule=\"evenodd\"/>", ink);
        left += 14.0f;
    }
    const juce::String name = clip ? "Clip" : "Pico";
    drawText(g, name, {left, area.getY(), area.getWidth() * 0.5f, area.getHeight()}, fonts::text(11.0f, 600), ink,
             juce::Justification::centredLeft);
    const juce::String value = peakDb ? draw::dbLabel(*peakDb) : juce::String::fromUTF8("\xe2\x80\x94");
    drawText(g, value, {area.getX(), area.getY(), area.getWidth() - 4.0f, area.getHeight()}, fonts::number(15.0f, 500),
             ink, juce::Justification::centredRight);
}

void drawLevel(juce::Graphics& g, juce::Rectangle<float> area, std::optional<double> levelDb)
{
    const auto apoio = token("texto-apoio");
    drawText(g, juce::String::fromUTF8("N\xc3\xadvel"), area.withTrimmedLeft(5.0f), fonts::text(11.0f, 500), apoio,
             juce::Justification::centredLeft);
    const juce::String value = levelDb ? draw::dbLabel(*levelDb) : juce::String::fromUTF8("\xe2\x80\x94");
    drawText(g, value, area.withTrimmedRight(5.0f), fonts::number(15.0f, 500), apoio, juce::Justification::centredRight);
}

void drawVisor(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text)
{
    g.setColour(token("visor"));
    g.fillRoundedRectangle(area, 2.0f);
    drawText(g, text, area, fonts::number(16.0f, 500), token("visor-texto"), juce::Justification::centred);
}

void drawMeterPair(juce::Graphics& g, juce::Rectangle<float> area, float columnW, std::optional<double> levelDb,
                   std::optional<double> peakDb, float lampH)
{
    const double level = levelDb.value_or(-100.0);
    const double peak = peakDb.value_or(-100.0);
    for (int column = 0; column < 2; ++column) {
        const float x = area.getX() + static_cast<float>(column) * (columnW + 2.0f);
        const juce::Rectangle<float> lamp{x, area.getY(), columnW, lampH};
        const juce::Rectangle<float> bar{x, area.getY() + lampH + 2.0f, columnW, area.getHeight() - lampH - 2.0f};
        draw::drawMeter(g, lamp, bar, level, peak, clipping(peakDb), token("texto"));
    }
}

void drawScale(juce::Graphics& g, juce::Rectangle<float> area, const std::vector<int>& marks, float fontPx)
{
    for (const int mark : marks) {
        const float y = area.getBottom() - static_cast<float>(clamp01(heightOfDb(mark) / 100.0)) * area.getHeight();
        juce::String label = mark > 0 ? "+" : "";
        label += mark == 0 ? juce::String{"0"} : juce::String(mark).replace("-", draw::kMinus);
        // "−100" é mais largo que a coluna: sobra para a esquerda, como no CSS
        drawText(g, label, {area.getX() - 8.0f, y - 7.0f, area.getWidth() + 8.0f, 14.0f}, fonts::number(fontPx, 500), token("texto-apoio"),
                 juce::Justification::centredRight);
    }
}

juce::String panLabel(double pan)
{
    const int percent = static_cast<int>(std::lround(std::fabs(pan) * 100.0));
    if (percent == 0) {
        return "C";
    }
    return (pan < 0.0 ? "E" : "D") + juce::String(percent);
}

void drawPanKnob(juce::Graphics& g, juce::Rectangle<float> area, double pan, juce::Colour arc)
{
    const auto centre = area.getCentre();
    const float unit = area.getWidth() / 34.0f;  // viewBox do SVG do mockup
    const float radius = 14.0f * unit;
    const auto sweep = static_cast<float>(juce::degreesToRadians(pan * kPanSweep));
    const auto dot = [&](float angle, float size) {
        g.fillEllipse(centre.x + radius * std::sin(angle) - size / 2.0f, centre.y - radius * std::cos(angle) - size / 2.0f,
                      size, size);
    };
    // trilho pontilhado (stroke-dasharray 0.1 6.5 com pontas redondas)
    g.setColour(token("texto-desabilitado"));
    for (int i = 0; i < 10; ++i) {
        dot(-juce::MathConstants<float>::pi * 0.75f + static_cast<float>(i) * 6.6f / 14.0f, 2.2f * unit);
    }
    g.setColour(arc);
    if (pan == 0.0) {
        dot(0.0f, 2.5f * unit);
    } else {
        juce::Path value;
        value.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, 0.0f, sweep, true);
        g.strokePath(value, juce::PathStrokeType{2.5f * unit, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
    }
    g.setColour(token("controle-ativo"));
    g.fillEllipse(juce::Rectangle<float>{20.0f * unit, 20.0f * unit}.withCentre(centre));
    g.setColour(token("campo"));
    g.drawEllipse(juce::Rectangle<float>{20.0f * unit, 20.0f * unit}.withCentre(centre), 1.5f * unit);
    juce::Path hand;
    hand.startNewSubPath(centre);
    hand.lineTo(centre.x + 9.0f * unit * std::sin(sweep), centre.y - 9.0f * unit * std::cos(sweep));
    g.setColour(token("texto"));
    g.strokePath(hand, juce::PathStrokeType{2.5f * unit, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
}

void drawArm(juce::Graphics& g, juce::Rectangle<float> area, bool armed, bool canArm)
{
    if (canArm) {
        draw::drawKey(g, area, token(armed ? "gravacao" : "controle"), armed, 2.0f);
    } else {
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(area, 2.0f);
    }
    draw::drawSvg(g, {area.getCentreX() - 5.0f, area.getCentreY() - 5.0f, 10.0f, 10.0f}, 10.0f, 10.0f,
                  "fill=\"currentColor\"", "<circle cx=\"5\" cy=\"5\" r=\"4.5\"/>",
                  token(!canArm ? "texto-desabilitado" : armed ? "gravacao-texto" : "texto-apoio"));
}

void drawSlot(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& plugin, float padX)
{
    const bool missing = plugin.endsWith(kMissing);
    const auto ink = token(missing ? "aviso" : "texto");
    g.setColour(token(missing ? "aviso-fundo" : "controle"));
    g.fillRoundedRectangle(area, 2.0f);
    auto text = area.reduced(padX, 0.0f);
    if (missing) {
        draw::drawSvg(g, {text.getX(), area.getCentreY() - 7.0f, 14.0f, 14.0f}, 14.0f, 14.0f,
                      draw::kStroke + draw::strokeWidth(1.6f), "<path d=\"M7 1.5 13 12.3H1zM7 5.6v3M7 10.5v0.1\"/>", ink);
        text.removeFromLeft(19.0f);
    }
    drawText(g, missing ? plugin.upToLastOccurrenceOf(kMissing, false, false) : plugin, text, fonts::text(11.0f, 500),
             ink, juce::Justification::centredLeft);
}

juce::String effectTitle(const EffectInfo& effect)
{
    const auto* spec = fx::specOf(effect.kind);
    return juce::String::fromUTF8(spec != nullptr ? spec->title : effect.name.c_str());
}

void drawEffectSlot(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& label, bool on)
{
    g.setColour(token("controle"));
    g.fillRoundedRectangle(area, 2.0f);
    drawText(g, label, area.reduced(4.0f, 0.0f), fonts::text(11.0f, 600), token(on ? "texto" : "texto-desabilitado"),
             juce::Justification::centred);
}

void drawEffectChip(juce::Graphics& g, juce::Point<float> at, const juce::String& name)
{
    const auto font = fonts::text(11.0f, 700);
    const juce::Rectangle<float> chip{at.x - 14.0f, at.y - 15.0f, font.getStringWidthFloat(name) + 38.0f, 30.0f};
    g.setColour(token("controle-ativo"));
    g.fillRoundedRectangle(chip, 2.0f);
    g.setColour(token("texto"));
    g.drawRoundedRectangle(chip.reduced(1.0f), 2.0f, 2.0f);
    for (int column = 0; column < 2; ++column) {
        for (int line = -1; line <= 1; ++line) {
            g.fillEllipse(chip.getX() + 10.0f + static_cast<float>(column) * 4.0f,
                          at.y + static_cast<float>(line) * 4.0f - 1.0f, 2.0f, 2.0f);
        }
    }
    drawText(g, name, chip.withTrimmedLeft(26.0f), font, token("texto"), juce::Justification::centredLeft);
}

void MixerSurface::paintEffectDrag(juce::Graphics& g)
{
    if (dragging_ && dragMoved_ && drag_.act == MixAct::effect) {
        drawEffectChip(g, pointer_, dragName_);
    }
}

void drawKeyButton(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& label, const char* fill,
                   bool pressed, const char* ink)
{
    draw::drawKey(g, area, token(fill), pressed, 2.0f);
    drawText(g, label, area, fonts::text(11.0f, 700), token(ink), juce::Justification::centred);
}

void drawPeakMini(juce::Graphics& g, juce::Rectangle<float> area, std::optional<double> peakDb)
{
    const bool clip = clipping(peakDb);
    g.setColour(token(clip ? "gravacao" : "visor"));
    g.fillRoundedRectangle(area, 2.0f);
    const auto ink = token(clip ? "gravacao-texto" : "visor-texto");
    drawText(g, clip ? "Clip" : "Pico", area.withTrimmedLeft(4.0f), fonts::text(10.0f, 600), ink, juce::Justification::centredLeft);
    const juce::String value = peakDb ? draw::dbLabel(*peakDb) : juce::String::fromUTF8("\xe2\x80\x94");
    drawText(g, value, area.withTrimmedRight(4.0f), fonts::number(11.0f, 500), ink, juce::Justification::centredRight);
}

void drawLevelMini(juce::Graphics& g, juce::Rectangle<float> area, std::optional<double> levelDb)
{
    g.setColour(token("campo"));
    g.fillRoundedRectangle(area, 2.0f);
    const auto apoio = token("texto-apoio");
    drawText(g, juce::String::fromUTF8("N\xc3\xadvel"), area.withTrimmedLeft(4.0f), fonts::text(10.0f, 500), apoio,
             juce::Justification::centredLeft);
    const juce::String value = levelDb ? draw::dbLabel(*levelDb) : juce::String::fromUTF8("\xe2\x80\x94");
    drawText(g, value, area.withTrimmedRight(4.0f), fonts::number(11.0f, 500), apoio, juce::Justification::centredRight);
}

juce::Rectangle<float> drawFaderZone(juce::Graphics& g, juce::Rectangle<float> zone, double gainDb, std::optional<double> levelDb,
                                     std::optional<double> peakDb)
{
    const float x = zone.getX();
    const float y = zone.getY();
    const float h = zone.getHeight();
    // escala com a borda direita em x+20 (rótulo de 24 px cabe "−100" sem cortar)
    drawScale(g, {x + 4.0f, y, 16.0f, h}, std::vector<int>{6, 0, -6, -12, -24, -100}, 9.0f);
    const juce::Rectangle<float> fader{x + 28.0f, y, 20.0f, h};
    drawFader(g, fader, gainDb, 20.0f, true);
    drawMeterPair(g, {x + 52.0f, y, 14.0f, h}, 6.0f, levelDb, peakDb, 4.0f);
    return fader;
}

void drawCompactVisor(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text)
{
    g.setColour(token("visor"));
    g.fillRoundedRectangle(area, 2.0f);
    drawText(g, text, area, fonts::number(11.0f, 500), token("visor-texto"), juce::Justification::centred);
}

MixerSurface::MixerSurface(Backend& backend) : backend_(backend) {}

const MixHit* MixerSurface::hitAt(juce::Point<float> at) const
{
    for (const auto& hit : hits_) {
        if (hit.area.contains(at)) {
            return &hit;
        }
    }
    return nullptr;
}

void MixerSurface::mouseDown(const juce::MouseEvent& e)
{
    const MixHit* found = hitAt(e.position);
    if (found == nullptr) {
        return;
    }
    const MixHit hit = *found;
    if (hit.act == MixAct::group) {
        if (onToggleGroup) {
            onToggleGroup(hit.row);
        }
        return;
    }
    if (hit.act == MixAct::addAudio || hit.act == MixAct::addMidi) {
        if (onAddTrack) {
            onAddTrack(hit.act == MixAct::addAudio ? TrackKind::audio : TrackKind::midi);
        }
        return;
    }
    if (hit.act == MixAct::effectAdd || hit.act == MixAct::effectList) {
        const auto& handler = hit.act == MixAct::effectAdd ? onAddEffect : onShowEffects;
        if (handler) {
            handler(hit.row, *this, hit.area.getSmallestIntegerContainer());
        }
        return;
    }
    if (hit.act == MixAct::effect) {
        const auto effects = backend_.effects().list(hit.row);
        if (effects.ok()) {
            for (const auto& info : effects.value()) {
                if (info.id == hit.effect) {
                    dragName_ = effectTitle(info);
                }
            }
        }
    }
    if (hit.act == MixAct::fader || hit.act == MixAct::pan || hit.act == MixAct::effect) {
        dragging_ = true;
        dragMoved_ = false;
        drag_ = hit;
        dragStartY_ = e.position.y;
        return;
    }
    onClick(hit);
    changed();
}

void MixerSurface::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging_) {
        return;
    }
    if (drag_.act == MixAct::fader) {
        const double position = clamp01((static_cast<double>(drag_.area.getBottom()) - e.position.y) / drag_.area.getHeight());
        if (setGain(drag_, draw::dbOfPosition(position), dragMoved_)) {
            dragMoved_ = true;
            changed();
        }
    } else if (drag_.act == MixAct::effect) {
        dragMoved_ = dragMoved_ || e.getDistanceFromDragStart() > 4;
        pointer_ = e.position;
        repaint();
    } else if (drag_.act == MixAct::pan) {
        const double pan = std::clamp(drag_.value + (static_cast<double>(dragStartY_) - e.position.y) / 100.0, -1.0, 1.0);
        if (setPan(drag_, pan, dragMoved_)) {
            dragMoved_ = true;
            changed();
        }
    }
}

void MixerSurface::mouseUp(const juce::MouseEvent& e)
{
    const bool effect = dragging_ && drag_.act == MixAct::effect;
    dragging_ = false;
    if (!effect) {
        return;
    }
    repaint();
    if (!dragMoved_) {
        if (onOpenEffect) {
            onOpenEffect(drag_.effect);
        }
        return;
    }
    // destino: a linha de efeito do mesmo canal mais perto do mouse; fora do canal, nada muda
    if (e.position.x < drag_.area.getX() || e.position.x > drag_.area.getRight()) {
        return;
    }
    const MixHit* target = nullptr;
    for (const auto& hit : hits_) {
        if (hit.act == MixAct::effect && hit.row == drag_.row &&
            (target == nullptr || std::abs(e.position.y - hit.area.getCentreY()) < std::abs(e.position.y - target->area.getCentreY()))) {
            target = &hit;
        }
    }
    if (target != nullptr && target->effect != drag_.effect) {
        report(backend_.effects().move(drag_.effect, static_cast<int>(target->value)));
        changed();
    }
}

void MixerSurface::mouseDoubleClick(const juce::MouseEvent& e)
{
    const MixHit* found = hitAt(e.position);
    if (found != nullptr && found->act == MixAct::peak) {
        resetPeaks(std::nullopt);
        changed();
    }
}

void MixerSurface::resetPeaks(std::optional<Id> row)
{
    if (row) {
        report(backend_.levels().resetPeak(*row));
        return;
    }
    for (const auto& level : backend_.levels().levels()) {
        report(backend_.levels().resetPeak(level.track));
    }
}

void MixerSurface::changed()
{
    if (onChanged) {
        onChanged();
    }
}

void MixerSurface::report(const daw::Status& status)
{
    if (!status.ok() && onStatus) {
        onStatus(status);
    }
}
}  // namespace daw::ui::mixer