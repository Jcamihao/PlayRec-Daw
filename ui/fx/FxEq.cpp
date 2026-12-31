// Parte do FxView que trata a curva dos EQs: pontos arrastáveis, fileira de bandas, menu da banda e A/B.
#include "ui/fx/FxView.h"

#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>
#include <utility>

namespace daw::ui {
namespace {
constexpr float kNode = 19.0f;
constexpr float kHit = 12.0f;  // alvo de 24 px em volta do ponto
constexpr float kBandRowH = 50.0f;
constexpr float kGap = 3.0f;
constexpr float kColumnW = 72.0f;
constexpr int kTypeOrder[6] = {3, 1, 0, 5, 2, 4};  // Corta-baixas, Shelf grave, Sino, Notch, Shelf agudo, Corta-altas
constexpr int kSlopes[3] = {12, 24, 48};

juce::String utf8(const std::string& text) { return juce::String::fromUTF8(text.c_str()); }

// Ícone da forma do filtro, numa caixa de 20 x 12 (desenho: TIPOS do mockup).
juce::Path typeIcon(int type)
{
    static const char* const paths[6] = {
        "M1 9.5C7 9.5 7 2.5 10 2.5S13 9.5 19 9.5",             // sino
        "M1 2.5H6C10 2.5 10 9.5 14 9.5H19",                     // shelf grave
        "M1 9.5H6C10 9.5 10 2.5 14 2.5H19",                     // shelf agudo
        "M2 10.5C3.5 4.5 5 2.5 8 2.5H18",                       // corta-baixas
        "M2 2.5H12C15 2.5 16.5 4.5 18 10.5",                    // corta-altas
        "M1 2.5H6C9 2.5 9 10.5 10 10.5C11 10.5 11 2.5 14 2.5H19"};  // notch
    return juce::Drawable::parseSVGPath(paths[std::clamp(type, 0, 5)]);
}
}  // namespace

bool bandHasGain(int type)
{
    return !fx::eq8IsCut(type) && type != 5;
}

int FxView::eqBands() const
{
    switch (spec_.kind) {
        case EffectKind::eq3: return 3;
        case EffectKind::eq5: return 5;
        case EffectKind::eq8: return fx::kEqBands;
        case EffectKind::geq10: return 10;
        case EffectKind::geq15: return 15;
        case EffectKind::geq31: return 31;
        default: return 0;
    }
}

juce::Rectangle<float> FxView::eqArea() const
{
    if (bandRow()) {
        const float top = window_ ? 67.0f : 30.0f;
        const float column = spec_.bandButtons ? kColumnW + kGap : 0.0f;  // gráficos não têm os botões à esquerda
        const float x = (window_ ? 9.0f : 3.0f) + column;
        const float cardW = 600.0f + (spec_.bandButtons ? 0.0f : kColumnW + kGap) + static_cast<float>(extra_);
        return {x, top, window_ ? static_cast<float>(getWidth()) - x - 9.0f - 75.0f : cardW, window_ ? 204.0f : 142.0f};
    }
    return window_ ? juce::Rectangle<float>{9.0f, 67.0f, 702.0f, 204.0f} : juce::Rectangle<float>{3.0f, 30.0f, 236.0f + static_cast<float>(extra_), 195.0f};
}

juce::Point<float> FxView::eqNode(int band) const
{
    const auto plot = fxgraph::eqPlot(eqArea(), !window_, bandRow());
    const auto i = static_cast<std::size_t>(band);
    const double freq = spec_.kind == EffectKind::eq3 ? fx::eq3PointFreq(band, points_[0].freq, points_[2].freq) : points_[i].freq;
    const double gain = !spec_.bandButtons || bandHasGain(bands_[i].type) ? points_[i].gain : 0.0;
    const float x = plot.getX() + static_cast<float>(fx::eqFreqToX(freq)) * plot.getWidth();
    const float y = plot.getY() + static_cast<float>(fx::eqDbToY(gain)) * plot.getHeight();
    return {std::clamp(x, plot.getX() + kHit, plot.getRight() - kHit), std::clamp(y, plot.getY() + kHit, plot.getBottom() - kHit)};
}

int FxView::eqNodeAt(juce::Point<float> p) const
{
    // o escolhido está por cima; entre os outros, o mais perto (31 bandas se sobrepõem)
    if (bandRow() && eqNode(bandSel_).getDistanceFrom(p) <= kNode / 2.0f) {
        return bandSel_;
    }
    int best = -1;
    float distance = kHit;
    for (int b = 0; b < eqBands(); ++b) {
        if (const float d = eqNode(b).getDistanceFrom(p); d <= distance) {
            best = b;
            distance = d;
        }
    }
    return best;
}

juce::Rectangle<float> FxView::bandCell(int band) const
{
    const auto area = eqArea();
    const int count = eqBands();
    const float gap = count > fx::kEqBands ? 1.0f : kGap;
    const float width = (area.getWidth() - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
    return {area.getX() + static_cast<float>(band) * (width + gap), area.getBottom() + kGap, width, kBandRowH};
}

int FxView::bandCellAt(juce::Point<float> p) const
{
    for (int b = 0; bandRow() && b < eqBands(); ++b) {
        if (bandCell(b).contains(p)) {
            return b;
        }
    }
    return -1;
}

void FxView::layoutEq8()
{
    // à esquerda só os três botões da banda escolhida: ganho, frequência e Q. À direita, a Saída.
    const auto area = eqArea();
    const float cell = (area.getHeight() + kGap + kBandRowH - 2.0f * kGap) / 3.0f;
    outKnob_->setBounds(juce::Rectangle<float>{area.getRight() + kGap, area.getY(), kColumnW, cell}.toNearestInt());
    if (spec_.bandFaders) {
        for (auto& knob : knobs_) {
            knob->setVisible(false);  // no gráfico os botões são só o dado: o ponto é quem aparece
        }
        return;
    }
    for (std::size_t i = 0; i < knobs_.size(); ++i) {
        const int row = static_cast<int>(i) / fx::kEqBands;
        const bool shown = static_cast<int>(i) % fx::kEqBands == bandSel_;
        knobs_[i]->setVisible(shown);
        if (shown) {
            knobs_[i]->setBounds(juce::Rectangle<float>{area.getX() - kColumnW - kGap, area.getY() + static_cast<float>(row) * (cell + kGap),
                                                        kColumnW, cell}.toNearestInt());
        }
    }
    knobs_[static_cast<std::size_t>(bandSel_)]->setDead(!bandHasGain(bands_[static_cast<std::size_t>(bandSel_)].type));
}

void FxView::readEq()
{
    const auto params = backend_.effects().params(effect_);
    if (!params.ok()) {
        return;
    }
    for (const auto& info : params.value()) {
        for (int b = 0; b < eqBands(); ++b) {
            const auto i = static_cast<std::size_t>(b);
            if (info.key == fx::bandKey(b, "freq")) {
                points_[i].freq = info.value;
            } else if (info.key == fx::bandKey(b, "gain")) {
                points_[i].gain = info.value;
            } else if (info.key == fx::bandKey(b, "q")) {
                points_[i].q = info.value;
            } else if (info.key == fx::bandKey(b, "type")) {
                bands_[i].type = static_cast<int>(info.value + 0.5);
            } else if (info.key == fx::bandKey(b, "slope")) {
                bands_[i].slope = static_cast<int>(info.value + 0.5);
            } else if (info.key == fx::bandKey(b, "on")) {
                bands_[i].on = info.value >= 0.5;
            }
        }
    }
    if (const auto curve = backend_.effects().response(effect_, 48000.0, fx::eqFreqs()); curve.ok()) {
        response_ = curve.value();
    }
    if (spec_.bandButtons) {
        knobs_[static_cast<std::size_t>(bandSel_)]->setDead(!bandHasGain(bands_[static_cast<std::size_t>(bandSel_)].type));
    }
}

void FxView::paintEqNodes(juce::Graphics& g) const
{
    const auto area = eqArea();
    if (spec_.kind == EffectKind::eq3) {
        // os dois cortes que separam as três partes
        const auto plot = fxgraph::eqPlot(area, !window_, false);
        const float dashes[] = {4.0f, 4.0f};
        g.setColour(token("texto-apoio"));
        for (const double freq : {points_[0].freq, points_[2].freq}) {
            const float x = plot.getX() + static_cast<float>(fx::eqFreqToX(freq)) * plot.getWidth();
            g.drawDashedLine({x, plot.getY(), x, plot.getBottom()}, dashes, 2, 1.0f);
        }
    }
    paintEqAutomation(g);
    const auto node = [this, &g](int b) {
        const auto i = static_cast<std::size_t>(b);
        const float size = eqBands() > 10 ? 15.0f : kNode;
        const auto circle = juce::Rectangle<float>{size, size}.withCentre(eqNode(b));
        const bool live = bands_[i].on;
        const bool selected = (bandRow() && b == bandSel_) || (eqDragging_ == EqDrag::node && b == eqDragBand_);
        const char* fill = !live ? "visor" : (!on_ ? "controle-ativo" : (selected ? "texto" : "lampada"));
        const char* ink = !live ? "texto-apoio" : (!on_ ? "texto" : (selected ? "texto-inverso" : "visor"));
        g.setColour(token(fill));
        g.fillEllipse(circle);
        g.setColour(token(!live ? "texto-apoio" : (selected ? "texto" : "visor")));
        g.drawEllipse(circle.reduced(1.0f), 2.0f);
        draw::drawText(g, juce::String{b + 1}, circle, fonts::text(size < kNode ? 9.0f : 11.0f, 700), token(ink), juce::Justification::centred);
    };
    for (int b = 0; b < eqBands(); ++b) {
        if (!bandRow() || b != bandSel_) {
            node(b);
        }
    }
    if (bandRow()) {
        node(bandSel_);
    }
    // balão do arrasto: ganho (ou Q nos cortes) e frequência
    if (eqDragging_ == EqDrag::node && eqMoved_) {
        const auto i = static_cast<std::size_t>(eqDragBand_);
        const auto at = eqNode(eqDragBand_);
        const bool hasGain = !spec_.bandButtons || bandHasGain(bands_[i].type);
        const double freq = spec_.kind == EffectKind::eq3 ? fx::eq3PointFreq(eqDragBand_, points_[0].freq, points_[2].freq)
                                                          : points_[i].freq;
        const juce::Rectangle<float> box{std::clamp(at.x - 40.0f, area.getX() + 4.0f, area.getRight() - 84.0f),
                                         at.y < area.getY() + 62.0f ? at.y + 17.0f : at.y - 57.0f, 80.0f, 38.0f};
        g.setColour(token("texto"));
        g.fillRoundedRectangle(box, 2.0f);
        const std::string value = hasGain ? fx::format(fx::Unit::db, points_[i].gain, true) : "Q " + fx::format(fx::Unit::q, points_[i].q);
        draw::drawText(g, utf8(value), box.withHeight(21.0f), fonts::text(14.0f, 700), token("texto-inverso"),
                       juce::Justification::centred);
        draw::drawText(g, utf8(fx::format(fx::Unit::hz, freq)), box.withTrimmedTop(20.0f), fonts::text(11.0f, 600),
                       token("texto-inverso"), juce::Justification::centred);
    }
}

void FxView::paintEqAutomation(juce::Graphics& g) const
{
    const auto plot = fxgraph::eqPlot(eqArea(), !window_, bandRow());
    for (int b = 0; b < eqBands(); ++b) {
        const auto key = fx::bandKey(b, "gain");
        for (std::size_t i = 0; i < knobs_.size(); ++i) {
            if (key != spec_.controls[i].key || !knobs_[i]->automated()) {
                continue;
            }
            const auto& control = spec_.controls[i];
            const auto y = [&](double norm) {
                return plot.getY() + static_cast<float>(fx::eqDbToY(fx::fromNorm(control, norm))) * plot.getHeight();
            };
            const float x = eqNode(b).x;
            const float low = y(knobs_[i]->autoLow()), high = y(knobs_[i]->autoHigh());
            g.setColour(token("texto"));
            g.fillRect(x - 0.75f, high, 1.5f, low - high);
            g.fillRect(x - 5.0f, high - 0.75f, 10.0f, 1.5f);
            g.fillRect(x - 5.0f, low - 0.75f, 10.0f, 1.5f);
        }
    }
}

void FxView::paintBands(juce::Graphics& g) const
{
    for (int b = 0; b < eqBands(); ++b) {
        const auto i = static_cast<std::size_t>(b);
        const auto cell = bandCell(b);
        const bool selected = b == bandSel_;
        const bool live = bands_[i].on && on_;
        g.setColour(token(selected ? "controle-ativo" : "superficie-2"));
        g.fillRect(cell);
        if (selected) {
            g.setColour(token(on_ ? "lampada" : "texto-apoio"));
            g.fillRect(cell.withTop(cell.getBottom() - 2.0f));
        }
        if (spec_.bandFaders) {
            // número, barra do ganho a partir do meio e, quando cabe, o valor
            const float size = std::min(16.0f, cell.getWidth() - 2.0f);
            const juce::Rectangle<float> dot{cell.getCentreX() - size / 2.0f, cell.getY() + 3.0f, size, size};
            g.setColour(token(on_ ? "lampada" : "controle-pressionado"));
            g.fillEllipse(dot);
            draw::drawText(g, juce::String{b + 1}, dot, fonts::text(size < 16.0f ? 9.0f : 11.0f, 700),
                           token(on_ ? "visor" : "texto"), juce::Justification::centred);
            const bool values = eqBands() <= 15;
            const float top = cell.getY() + 23.0f;
            const float height = values ? 11.0f : 22.0f;
            const float middle = top + height / 2.0f;
            g.setColour(token("visor"));
            g.fillRect(cell.getCentreX() - 4.0f, top, 8.0f, height);
            const auto length = static_cast<float>(points_[i].gain / 12.0) * height / 2.0f;
            g.setColour(token(on_ ? "lampada" : "texto-desabilitado"));
            g.fillRect(juce::Rectangle<float>::leftTopRightBottom(cell.getCentreX() - 4.0f, std::min(middle, middle - length),
                                                                  cell.getCentreX() + 4.0f, std::max(middle, middle - length)));
            g.setColour(token("texto-apoio"));
            g.fillRect(cell.getCentreX() - 5.0f, middle - 0.5f, 10.0f, 1.0f);
            if (values) {
                draw::drawText(g, utf8(fx::format(fx::Unit::db, points_[i].gain, true)),
                               cell.withTrimmedTop(35.0f).withTrimmedBottom(2.0f), fonts::text(10.0f, 600),
                               token(!live ? "texto-apoio" : (selected ? "texto" : "visor-texto")),
                               juce::Justification::centred);
            }
            continue;
        }
        // em cima: número (liga e desliga) e tipo (abre a lista)
        const auto top = cell.withHeight(25.0f);
        const juce::Rectangle<float> dot{top.getX() + 4.0f, top.getCentreY() - 8.0f, 16.0f, 16.0f};
        if (bands_[i].on) {
            g.setColour(token(on_ ? "lampada" : "controle-pressionado"));
            g.fillEllipse(dot);
        } else {
            g.setColour(token("texto-apoio"));
            g.drawEllipse(dot.reduced(0.5f), 1.0f);
        }
        draw::drawText(g, juce::String{b + 1}, dot, fonts::text(11.0f, 700),
                       token(!bands_[i].on ? "texto-apoio" : (on_ ? "visor" : "texto")), juce::Justification::centred);
        g.setColour(token(live ? "texto" : "texto-apoio"));
        g.strokePath(typeIcon(bands_[i].type), juce::PathStrokeType{1.6f},
                     juce::AffineTransform::translation(top.getRight() - 37.0f, top.getCentreY() - 6.0f));
        juce::Path chevron;
        chevron.startNewSubPath(top.getRight() - 12.0f, top.getCentreY() - 1.5f);
        chevron.lineTo(top.getRight() - 9.0f, top.getCentreY() + 1.5f);
        chevron.lineTo(top.getRight() - 6.0f, top.getCentreY() - 1.5f);
        g.strokePath(chevron, juce::PathStrokeType{1.5f});
        // embaixo: ganho, ou a frequência quando o filtro não usa ganho
        const std::string value = bandHasGain(bands_[i].type) ? fx::format(fx::Unit::db, points_[i].gain, true)
                                                              : fx::format(fx::Unit::hz, points_[i].freq);
        draw::drawText(g, utf8(value), cell.withTrimmedTop(25.0f).withTrimmedBottom(2.0f), fonts::text(13.0f, 600),
                       token(!live ? "texto-apoio" : (selected ? "texto" : "visor-texto")), juce::Justification::centred);
    }
}

void FxView::selectBand(int band)
{
    if (bandRow() && band != bandSel_) {
        bandSel_ = band;
        layoutEq8();
        repaint();
    }
}

bool FxView::eqMouseDown(const juce::MouseEvent& e)
{
    eqDragging_ = EqDrag::none;
    eqMoved_ = false;
    const int node = eqNodeAt(e.position);
    const int cell = bandCellAt(e.position);
    const int band = node >= 0 ? node : cell;
    if (band < 0) {
        return false;
    }
    selectBand(band);
    if (e.mods.isPopupMenu()) {
        showBandMenu(band);
        return true;
    }
    if (spec_.bandButtons && cell >= 0 && e.position.y < bandCell(cell).getCentreY()) {
        if (e.position.x < bandCell(cell).getX() + 24.0f) {
            setEq(band, "on", bands_[static_cast<std::size_t>(band)].on ? 0.0 : 1.0, false);
            changed();
        } else {
            showBandMenu(band);
        }
        return true;
    }
    eqDragging_ = node >= 0 ? EqDrag::node : EqDrag::value;
    eqDragBand_ = band;
    eqStart_ = points_[static_cast<std::size_t>(band)];
    repaint();
    return true;
}

void FxView::mouseUp(const juce::MouseEvent& e)
{
    if (pieceGrab_) {  // fim do arrasto da peça pelo cabeçalho (card)
        pieceGrab_ = false;
        if (std::exchange(pieceMoving_, false) && onPieceDrag) {
            onPieceDrag(2, getPosition() + e.getPosition());
        }
        return;
    }
    if (eqDragging_ != EqDrag::none) {
        eqDragging_ = EqDrag::none;
        if (eqMoved_) {
            changed();
        }
        repaint();
    }
}

void FxView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const int band = eqBands() > 0 ? eqNodeAt(e.position) : -1;
    if (band < 0 || spec_.bandFaders) {  // o Q dos gráficos é fixo no motor
        juce::Component::mouseWheelMove(e, wheel);  // rola a cadeia
        return;
    }
    const float delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;  // Shift troca o eixo
    const auto now = juce::Time::getMillisecondCounter();
    const bool continuing = band == wheelBand_ && now - wheelTime_ < 500;
    wheelBand_ = band;
    wheelTime_ = now;
    selectBand(band);
    setEq(band, "q", fx::eqWheelQ(points_[static_cast<std::size_t>(band)].q, delta, e.mods.isShiftDown()), continuing);
    changed();
}

// Grava um ajuste de banda no motor; a tela inteira relê o motor.
void FxView::setEq(int band, const char* suffix, double value, bool continuing)
{
    const auto key = fx::bandKey(band, suffix);
    // não passa da faixa do botão (EQ 3: grave até 1 kHz, agudo a partir de 1 kHz)
    for (const auto& control : spec_.controls) {
        if (key == control.key) {
            value = std::clamp(value, control.min, control.max);
        }
    }
    const auto status = backend_.effects().setParam(effect_, key, value, continuing);
    if (!status.ok()) {
        if (onStatus) {
            onStatus(status);
        }
        return;
    }
    refresh();
}

void FxView::showBandMenu(int band)
{
    const auto i = static_cast<std::size_t>(band);
    juce::PopupMenu menu;
    menu.addSectionHeader("Banda " + juce::String{band + 1} + ", " + utf8(fx::format(fx::Unit::hz, points_[i].freq)));
    if (spec_.bandButtons) {
        for (const int type : kTypeOrder) {
            menu.addItem(10 + type, juce::String::fromUTF8(fx::eq8TypeName(type)), true, bands_[i].type == type);
        }
        if (fx::eq8IsCut(bands_[i].type)) {
            menu.addSeparator();
            for (const int slope : kSlopes) {
                menu.addItem(100 + slope, juce::String{slope} + " dB por oitava", true, bands_[i].slope == slope);
            }
        }
        menu.addSeparator();
    }
    if (!spec_.bandFaders) {  // o motor não liga e desliga banda dos gráficos
        menu.addItem(1, bands_[i].on ? "Desligar banda" : "Ligar banda");
    }
    menu.addItem(2, "Zerar ganho", !spec_.bandButtons || bandHasGain(bands_[i].type));
    menu.showMenuAsync({}, [safe = juce::Component::SafePointer<FxView>(this), band](int id) {
        if (safe == nullptr || id == 0) {
            return;
        }
        if (id == 1) {
            safe->setEq(band, "on", safe->bands_[static_cast<std::size_t>(band)].on ? 0.0 : 1.0, false);
        } else if (id == 2) {
            safe->setEq(band, "gain", 0.0, false);
        } else if (id >= 100) {
            safe->setEq(band, "slope", id - 100, false);
        } else {
            safe->setEq(band, "type", id - 10, false);
        }
        safe->changed();
    });
}

fx::AbCompare& FxView::compare() const
{
    // dura a sessão, por projeto e efeito: a peça e a janela do mesmo efeito enxergam o mesmo A/B
    static std::map<std::pair<std::string, Id>, fx::AbCompare> sides;
    const auto path = backend_.project().path();
    return sides[{path.ok() ? path.value().string() : std::string{}, effect_}];
}

std::map<std::string, double> FxView::values() const
{
    std::map<std::string, double> out;
    if (const auto params = backend_.effects().params(effect_); params.ok()) {
        for (const auto& info : params.value()) {
            out[info.key] = info.value;
        }
    }
    return out;
}

void FxView::write(const std::map<std::string, double>& wanted)
{
    const auto current = values();
    bool continuing = false;
    for (const auto& [key, value] : wanted) {
        const auto found = current.find(key);
        if (found == current.end() || found->second == value) {
            continue;
        }
        const auto status = backend_.effects().setParam(effect_, key, value, continuing);
        if (!status.ok() && onStatus) {
            onStatus(status);
        }
        continuing = continuing || status.ok();
    }
    refresh();
    changed();
}

void FxView::paintCompare(juce::Graphics& g) const
{
    const auto a = areas();
    const int active = compare().active;
    const auto button = [&g](juce::Rectangle<float> r, const juce::String& text, bool lit) {
        if (r.isEmpty()) {
            return;
        }
        g.setColour(token(lit ? "ligado" : "controle"));
        g.fillRoundedRectangle(r, 2.0f);
        if (lit) {
            g.setColour(token("lampada"));
            g.fillRect(r.withTop(r.getBottom() - 2.0f));
        }
        draw::drawText(g, text, r, fonts::text(12.0f, 700), token(lit ? "ligado-texto" : "texto"), juce::Justification::centred);
    };
    button(a.sideA, "A", active == 0);
    button(a.sideB, "B", active == 1);
    button(a.copy, active == 0 ? "Copiar para B" : "Copiar para A", false);
    button(a.zero, window_ ? "Zerar tudo" : "Zerar", false);
}

bool FxView::compareClick(juce::Point<float> p)
{
    const auto a = areas();
    if (a.sideA.contains(p) || a.sideB.contains(p)) {
        if ((a.sideB.contains(p) ? 1 : 0) != compare().active) {
            write(compare().swap(values()));
            repaint();
        }
        return true;
    }
    if (a.copy.contains(p)) {
        compare().copyToOther(values());
        return true;
    }
    if (a.zero.contains(p)) {
        std::map<std::string, double> flat{{"out", 0.0}};
        for (int b = 0; b < eqBands(); ++b) {
            flat[fx::bandKey(b, "gain")] = 0.0;
        }
        write(flat);
        return true;
    }
    return false;
}
}  // namespace daw::ui
