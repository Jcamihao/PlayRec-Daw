#include "ui/mixer/MixerPaint.h"

#include "ui/fx/FxModel.h"

#include "core/GainDb.h"
#include "core/Pan.h"
#include "ui/mixer/MixerScale.h"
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

void drawPeakValue(juce::Graphics& g, juce::Rectangle<float> area, std::optional<double> peakDb, float radius)
{
    const bool clip = clipping(peakDb);
    const float round = std::min(radius, area.getHeight() / 2.0f);
    g.setColour(token(clip ? "gravacao" : "visor"));
    g.fillRoundedRectangle(area, round);
    g.setColour(token(clip ? "gravacao-texto" : "borda"));
    g.drawRoundedRectangle(area.reduced(0.5f), round, 1.0f);
    const auto ink = token(clip ? "gravacao-texto" : "visor-texto");
    const juce::String value = peakDb ? draw::dbLabel(*peakDb, true) : draw::kMinus + draw::kInfinity;
    const auto font = fonts::number(15.0f, 500);
    auto text = area;
    if (clip) {
        const float left = area.getCentreX() - (font.getStringWidthFloat(value) + 14.0f) / 2.0f;
        draw::drawSvg(g, {left, area.getCentreY() - 5.5f, 11.0f, 11.0f}, 12.0f, 12.0f, "fill=\"currentColor\"",
                      "<path d=\"M6 .6 11.7 11H.3zM5.3 4v3.6h1.4V4zM5.3 8.5v1.4h1.4V8.5z\" fill-rule=\"evenodd\"/>", ink);
        text = area.withLeft(left + 13.0f);
    }
    drawText(g, value, text, font, ink, juce::Justification::centred);
}

void drawVolume(juce::Graphics& g, juce::Rectangle<float> area, double gainDb, float fontPx, bool bordered)
{
    g.setColour(token("visor"));
    g.fillRoundedRectangle(area, 1.0f);
    if (bordered) {
        g.setColour(token("borda"));
        g.drawRoundedRectangle(area.reduced(0.5f), 1.0f, 1.0f);
    }
    drawText(g, draw::dbLabel(gainDb, true), area, fonts::number(fontPx, 500), token("visor-texto"),
             juce::Justification::centred);
}

void drawSlot(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& name, bool on, const juce::String& more,
              bool centred)
{
    const bool missing = name.endsWith(kMissing);
    const auto ink = token(missing ? "aviso" : on ? "texto" : "texto-desabilitado");
    g.setColour(token(missing ? "aviso-fundo" : "controle"));
    g.fillRoundedRectangle(area, centred ? 1.0f : 2.0f);
    auto text = area.reduced(centred ? 5.0f : 4.0f, 0.0f);
    const juce::String shown = missing ? name.upToLastOccurrenceOf(kMissing, false, false) : name;
    const auto font = fonts::text(11.0f, 500);
    if (missing) {
        const float left = centred ? std::max(text.getX(), area.getCentreX() - (font.getStringWidthFloat(shown) + 18.0f) / 2.0f)
                                   : text.getX();
        draw::drawSvg(g, {left, area.getCentreY() - 7.0f, 14.0f, 14.0f}, 14.0f, 14.0f,
                      draw::kStroke + draw::strokeWidth(1.6f), "<path d=\"M7 1.5 13 12.3H1zM7 5.6v3M7 10.5v0.1\"/>", ink);
        text.setLeft(left + 18.0f);
    }
    if (more.isNotEmpty()) {
        drawText(g, more, text.removeFromRight(font.getStringWidthFloat(more)), font, token("texto-apoio"),
                 juce::Justification::centredRight);
        text.removeFromRight(3.0f);
    }
    drawText(g, shown, text, font, ink, centred && !missing ? juce::Justification::centred : juce::Justification::centredLeft);
}

void drawAdd(juce::Graphics& g, juce::Rectangle<float> area, float fontPx)
{
    g.setColour(token("campo"));
    g.fillRoundedRectangle(area, 2.0f);
    drawText(g, "+", area, fonts::text(fontPx), token("texto-apoio"), juce::Justification::centred);
}

void drawMonitor(juce::Graphics& g, juce::Rectangle<float> area, MonitorMode mode, Id row, bool hasInput, bool speaker,
                 std::vector<MixHit>& hits)
{
    g.saveState();
    if (!hasInput) {
        g.beginTransparencyLayer(0.45f);
    }
    g.setColour(token("campo"));
    g.fillRoundedRectangle(area, 2.0f);
    auto inner = area.reduced(2.0f);
    if (speaker) {
        const auto box = inner.removeFromLeft(16.0f).withSizeKeepingCentre(14.0f, 14.0f);
        inner.removeFromLeft(2.0f);
        const char* sound = mode == MonitorMode::off ? "M10.5 6l4 4M14.5 6l-4 4"
                            : mode == MonitorMode::on ? "M10.3 5.6a3.4 3.4 0 0 1 0 4.8M12.5 3.6a6.2 6.2 0 0 1 0 8.8"
                                                      : "M11 8h3.5";
        draw::drawSvg(g, box, 16.0f, 16.0f, draw::kStroke + draw::strokeWidth(1.6f),
                      std::string{"<path d=\"M1.5 6H4l3.5-3v10L4 10H1.5z\" fill=\"currentColor\"/><path d=\""} + sound + "\"/>",
                      token(mode == MonitorMode::off ? "texto-apoio" : "texto"));
    }
    struct Segment {
        MonitorMode mode;
        const char* label;
    };
    const float width = (inner.getWidth() - 4.0f) / 3.0f;
    for (const auto& [value, label] : {Segment{MonitorMode::off, "Off"}, Segment{MonitorMode::automatic, "Auto"},
                                       Segment{MonitorMode::on, "On"}}) {
        const auto segment = inner.removeFromLeft(width);
        inner.removeFromLeft(2.0f);
        const bool selected = value == mode;
        const char* ink = !selected ? "texto-apoio" : value == MonitorMode::on ? "ligado-texto" : "texto";
        if (selected) {
            g.setColour(token(value == MonitorMode::off ? "controle-ativo" : value == MonitorMode::on ? "ligado" : "controle"));
            g.fillRoundedRectangle(segment, 1.0f);
            if (value == MonitorMode::on) {
                g.setColour(token("lampada"));
                g.fillRect(segment.withTop(segment.getBottom() - 2.0f));
            }
            if (value != MonitorMode::off) {
                g.setColour(token(value == MonitorMode::on ? "ligado" : "lampada"));
                g.drawRoundedRectangle(segment.reduced(0.5f), 1.0f, 1.0f);
            }
        }
        drawText(g, label, segment, fonts::text(11.0f, 600), token(ink), juce::Justification::centred);
        if (hasInput) {
            hits.push_back({segment, MixAct::monitor, row, static_cast<double>(static_cast<int>(value))});
        }
    }
    if (!hasInput) {
        g.endTransparencyLayer();
    }
    g.restoreState();
}

void drawRulerMeter(juce::Graphics& g, juce::Rectangle<float> area, float columnW, std::optional<double> levelDb,
                    std::optional<double> peakDb)
{
    const float bottom = area.getBottom();
    const float height = area.getHeight();
    const auto at = [&](double position) { return bottom - static_cast<float>(position) * height; };
    const double level = levelDb.value_or(-100.0);
    const auto lit = static_cast<float>(rulerPosition(level));
    const auto average = static_cast<float>(rulerPosition(level - 8.0));
    for (int column = 0; column < 2; ++column) {
        const juce::Rectangle<float> bar{area.getX() + static_cast<float>(column) * (columnW + 1.0f), area.getY(), columnW, height};
        g.setColour(token("medidor-fundo"));
        g.fillRoundedRectangle(bar, 1.0f);
        const auto band = [&](float from, float to, const char* colour) {
            const float high = std::min(to, lit);
            if (high > from) {
                g.setColour(token(colour));
                g.fillRect(bar.getX(), at(high), columnW, (high - from) * height);
            }
        };
        band(0.0f, 0.8f, "medidor");
        band(0.8f, 0.89f, "medidor-alto");
        band(0.89f, 1.0f, "medidor-pico");
        if (lit > average) {
            // acima do nível médio a barra fica escura (nível do momento)
            g.setColour(token("medidor-fundo").withMultipliedAlpha(0.5f));
            g.fillRect(bar.getX(), at(lit), columnW, (lit - average) * height);
        }
        g.setColour(token("medidor-fundo"));
        for (float d = 3.0f; d < height; d += 5.0f) {
            g.fillRect(bar.getX(), std::max(bar.getY(), bottom - d - 2.0f), columnW, std::min(2.0f, height - d));
        }
        if (peakDb && *peakDb > -100.0) {
            g.setColour(token("texto"));
            g.fillRect(bar.getX(), at(std::min(0.99, rulerPosition(*peakDb))) - 2.0f, columnW, 2.0f);
        }
    }
    g.setColour(token("texto-desabilitado"));
    g.fillRect(area.getX(), at(0.89) - 1.0f, columnW * 2.0f + 1.0f, 1.0f);
}

void drawRulerFader(juce::Graphics& g, juce::Rectangle<float> area, double gainDb, Id row, std::vector<MixHit>& hits)
{
    const float bottom = area.getBottom();
    const float height = area.getHeight();
    const auto font = fonts::number(13.0f, 500);
    for (const int mark : {6, 0, -6, -12, -18, -24, -30, -36, -42, -48, -54, -60}) {
        const float y = bottom - static_cast<float>(rulerPosition(mark)) * height;
        g.setColour(token("texto-desabilitado"));
        g.fillRect(area.getX(), y - 1.0f, 5.0f, 1.0f);
        drawText(g, juce::String(std::abs(mark)), {area.getX() + 9.0f, y - 6.0f, area.getWidth() - 9.0f, 12.0f}, font,
                 token("texto-apoio"), juce::Justification::centredRight);
    }
    const float width = std::clamp(0.014f * height + 7.3f, 9.0f, 14.0f);
    const float tall = width * 14.0f / 12.0f;
    const juce::Rectangle<float> thumb{area.getX() + 1.0f,
                                       bottom - static_cast<float>(rulerPosition(gainDb)) * height - tall / 2.0f, width, tall};
    juce::Path triangle;
    triangle.addTriangle(thumb.getX() + width / 12.0f, thumb.getCentreY(), thumb.getRight() - width / 12.0f,
                         thumb.getY() + tall / 14.0f, thumb.getRight() - width / 12.0f, thumb.getBottom() - tall / 14.0f);
    g.setColour(token("fader"));
    g.fillPath(triangle);
    g.setColour(token("campo"));
    g.strokePath(triangle, juce::PathStrokeType{1.0f, juce::PathStrokeType::curved});
    hits.push_back({area.withWidth(area.getWidth() - 9.0f), MixAct::rulerFader, row, gainDb});
}

void drawKeyButton(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& label, float fontPx,
                   const char* fill, bool pressed, const char* ink)
{
    draw::drawKey(g, area, token(fill), pressed, 2.0f);
    drawText(g, label, area, fonts::text(fontPx, 700), token(ink), juce::Justification::centred);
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

void drawPanArc(juce::Graphics& g, juce::Rectangle<float> area, double pan, juce::Colour arc)
{
    // viewBox "-1 -5 36 36" do mockup: círculo em (17, 17), raio 14
    const float unit = area.getWidth() / 36.0f;
    const juce::Point<float> centre{area.getX() + 18.0f * unit, area.getY() + 22.0f * unit};
    const float radius = 14.0f * unit;
    const auto sweep = static_cast<float>(juce::degreesToRadians(pan * kPanSweep));
    const juce::PathStrokeType stroke{3.0f * unit, juce::PathStrokeType::curved, juce::PathStrokeType::rounded};
    const auto arcPath = [&](float from, float to) {
        juce::Path path;
        path.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, from, to, true);
        return path;
    };
    g.setColour(token("texto-desabilitado"));
    g.strokePath(arcPath(-juce::MathConstants<float>::pi * 0.75f, juce::MathConstants<float>::pi * 0.75f), stroke);
    g.setColour(arc);
    if (pan == 0.0) {
        g.fillEllipse(centre.x - 1.5f * unit, centre.y - radius - 1.5f * unit, 3.0f * unit, 3.0f * unit);
    } else {
        g.strokePath(arcPath(0.0f, sweep), stroke);
    }
    juce::Path hand;
    hand.startNewSubPath(centre);
    hand.lineTo(centre.x + 9.0f * unit * std::sin(sweep), centre.y - 9.0f * unit * std::cos(sweep));
    g.setColour(token("texto"));
    g.strokePath(hand, stroke);
    juce::Path mark;
    mark.addTriangle(centre.x - 3.5f * unit, area.getY() + 0.5f * unit, centre.x + 3.5f * unit, area.getY() + 0.5f * unit,
                     centre.x, area.getY() + 4.5f * unit);
    g.setColour(token("texto-apoio"));
    g.fillPath(mark);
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

juce::String effectTitle(const EffectInfo& effect)
{
    const auto* spec = fx::specOf(effect.kind);
    return juce::String::fromUTF8(spec != nullptr ? spec->title : effect.name.c_str());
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
    if (hit.act == MixAct::fader || hit.act == MixAct::rulerFader || hit.act == MixAct::pan || hit.act == MixAct::effect) {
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
    // O tremido do clique (e do duplo clique) não muda fader nem pan.
    if (!dragging_ || (!dragMoved_ && e.getDistanceFromDragStart() < 3)) {
        return;
    }
    if (drag_.act == MixAct::fader || drag_.act == MixAct::rulerFader) {
        const double position = clamp01((static_cast<double>(drag_.area.getBottom()) - e.position.y) / drag_.area.getHeight());
        const double db = drag_.act == MixAct::fader ? draw::dbOfPosition(position) : rulerDb(position);
        if (setGain(drag_, db, dragMoved_)) {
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
    if (found == nullptr) {
        return;
    }
    const MixHit hit = *found;
    if (hit.act == MixAct::peak) {
        resetPeaks(std::nullopt);
    } else if (hit.act == MixAct::fader || hit.act == MixAct::rulerFader) {
        setGain(hit, defaultGainDb(), false);
    } else if (hit.act == MixAct::pan) {
        setPan(hit, 0.0, false);
    } else {
        return;
    }
    changed();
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