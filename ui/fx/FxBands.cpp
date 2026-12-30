#include "ui/fx/FxBands.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>
#include <cmath>

namespace daw::ui {
namespace {
constexpr float kTopH = 22.0f;    // número da banda, em cima (bolinha de 17 px)
constexpr float kBadge = 17.0f;
constexpr float kValueH = 16.0f;  // valor em dB, embaixo
constexpr float kPad = 4.0f;      // folga da trilha até o nome e o valor
constexpr float kTrackW = 4.0f;
constexpr float kThumbW = 22.0f;
constexpr float kThumbH = 6.0f;

// Valor da banda na tela: sinal e uma casa, sem unidade (cabe numa coluna estreita).
std::string gainText(double db) { return (db >= 0.05 ? "+" : "") + fx::decimal(db, 1); }
}  // namespace

FxBands::FxBands(std::size_t count) : values_(count, 0.0)
{
    setWantsKeyboardFocus(true);
}

void FxBands::setValue(int band, double db)
{
    if (band < 0 || band >= static_cast<int>(values_.size())) {
        return;
    }
    auto& value = values_[static_cast<std::size_t>(band)];
    if (std::abs(value - db) > 1e-6) {
        value = db;
        repaint();
    }
}

void FxBands::setOn(bool on)
{
    if (on != on_) {
        on_ = on;
        repaint();
    }
}

float FxBands::trackTop() const { return kTopH + kPad; }

float FxBands::trackBottom() const { return static_cast<float>(getHeight()) - kValueH - kPad; }

float FxBands::yOf(double db) const
{
    const double t = std::clamp((12.0 - db) / 24.0, 0.0, 1.0);  // +12 em cima, -12 embaixo
    return trackTop() + static_cast<float>(t) * (trackBottom() - trackTop());
}

juce::Rectangle<float> FxBands::cellOf(int band) const
{
    const float width = static_cast<float>(getWidth()) / static_cast<float>(values_.size());
    return {static_cast<float>(band) * width, 0.0f, width, static_cast<float>(getHeight())};
}

int FxBands::bandAt(juce::Point<float> p) const
{
    const int count = static_cast<int>(values_.size());
    if (count == 0 || p.x < 0.0f || p.x >= static_cast<float>(getWidth())) {
        return -1;
    }
    const float width = static_cast<float>(getWidth()) / static_cast<float>(count);
    return std::min(count - 1, static_cast<int>(p.x / width));
}

void FxBands::paint(juce::Graphics& g)
{
    const float top = trackTop();
    const float bottom = trackBottom();
    const float zeroY = yOf(0.0);
    for (std::size_t i = 0; i < values_.size(); ++i) {
        const int band = static_cast<int>(i);
        const auto cell = cellOf(band);
        const float cx = cell.getCentreX();
        const float y = yOf(values_[i]);
        const juce::Rectangle<float> badge{cx - kBadge / 2.0f, (kTopH - kBadge) / 2.0f, kBadge, kBadge};
        g.setColour(token(on_ ? "lampada" : "texto-apoio"));
        g.fillEllipse(badge);
        draw::drawText(g, juce::String{band + 1}, badge, fonts::text(11.0f, 700), token("texto-inverso"),
                       juce::Justification::centred);
        g.setColour(token("visor"));
        g.fillRect(juce::Rectangle<float>{cx - kTrackW / 2.0f, top, kTrackW, bottom - top});
        g.setColour(token("controle-ativo"));  // linha de 0 dB
        g.fillRect(juce::Rectangle<float>{cell.getX() + 2.0f, zeroY, cell.getWidth() - 4.0f, 1.0f});
        if (std::abs(values_[i]) >= 0.05) {  // do zero até o valor
            g.setColour(token(on_ ? "lampada" : "texto-desabilitado"));
            g.fillRect(juce::Rectangle<float>{cx - kTrackW / 2.0f, std::min(y, zeroY), kTrackW, std::abs(y - zeroY)});
        }
        const bool focused = hasKeyboardFocus(false) && band == focus_;
        g.setColour(token(focused ? "foco" : (on_ ? "texto" : "texto-apoio")));
        g.fillRoundedRectangle(juce::Rectangle<float>{cx - kThumbW / 2.0f, y - kThumbH / 2.0f, kThumbW, kThumbH}, 2.0f);
        draw::drawText(g, juce::String::fromUTF8(gainText(values_[i]).c_str()), {cell.getX(), static_cast<float>(getHeight()) - kValueH, cell.getWidth(), kValueH},
                       fonts::text(11.0f, 600), token(on_ ? "texto" : "texto-apoio"), juce::Justification::centred);
    }
}

void FxBands::change(int band, double db, bool continuing)
{
    setValue(band, db);
    if (onSet) {
        onSet(band, db, continuing);
    }
}

void FxBands::mouseDown(const juce::MouseEvent& e)
{
    band_ = bandAt(e.position);
    if (band_ < 0) {
        return;
    }
    focus_ = band_;
    moved_ = false;
    startDb_ = values_[static_cast<std::size_t>(band_)];
    grabKeyboardFocus();
    repaint();
}

void FxBands::mouseDrag(const juce::MouseEvent& e)
{
    if (band_ < 0) {
        return;
    }
    const int dy = e.getDistanceFromDragStartY();
    if (!moved_ && std::abs(dy) < 2) {
        return;
    }
    const bool continuing = moved_;
    moved_ = true;
    change(band_, fx::faderGain(startDb_, dy, trackBottom() - trackTop(), e.mods.isShiftDown()), continuing);
}

void FxBands::mouseUp(const juce::MouseEvent&)
{
    if (band_ >= 0 && moved_ && onGestureEnd) {
        onGestureEnd();
    }
    band_ = -1;
    moved_ = false;
    repaint();
}

void FxBands::mouseDoubleClick(const juce::MouseEvent& e)
{
    const int band = bandAt(e.position);
    if (band < 0) {
        return;
    }
    focus_ = band;
    change(band, 0.0, false);
    if (onGestureEnd) {
        onGestureEnd();
    }
}

bool FxBands::keyPressed(const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    const int dir = code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey    ? 1
                    : code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey ? -1
                                                                                         : 0;
    if (dir == 0 || values_.empty() || key.getModifiers().isCtrlDown() || key.getModifiers().isAltDown()) {
        return false;  // atalhos e Esc sobem para a janela
    }
    change(focus_, fx::faderStep(values_[static_cast<std::size_t>(focus_)], dir), false);
    if (onGestureEnd) {
        onGestureEnd();
    }
    return true;
}
}  // namespace daw::ui
