#include "ui/fx/FxBands.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>
#include <cmath>

namespace daw::ui {
namespace {
constexpr float kTopH = 22.0f;   // número da banda, em cima (bolinha de 17 px)
constexpr float kBadge = 17.0f;
constexpr float kValueH = 16.0f;  // valor em dB, embaixo
constexpr float kPad = 4.0f;      // folga da trilha até o número e o valor
constexpr float kTrackW = 4.0f;
constexpr float kThumbW = 22.0f;
constexpr float kThumbH = 6.0f;
constexpr float kNarrow = 28.0f;  // coluna mais estreita que isso usa letra menor

// Valor da banda na tela: sinal e uma casa, sem unidade (cabe numa coluna estreita).
std::string gainText(double db) { return (db >= 0.05 ? "+" : "") + fx::decimal(db, 1); }
}  // namespace

FxBands::FxBands(std::size_t count, int rows)
    : values_(count, 0.0), rows_(std::max(1, rows)), cols_(std::max(1, static_cast<int>((count + static_cast<std::size_t>(rows_) - 1) / static_cast<std::size_t>(rows_))))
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

float FxBands::trackHeight() const
{
    return static_cast<float>(getHeight()) / static_cast<float>(rows_) - kTopH - kValueH - 2.0f * kPad;
}

float FxBands::yOf(int band, double db) const
{
    const auto cell = cellOf(band);
    const float top = cell.getY() + kTopH + kPad;
    const float bottom = cell.getBottom() - kValueH - kPad;
    const double t = std::clamp((12.0 - db) / 24.0, 0.0, 1.0);  // +12 em cima, -12 embaixo
    return top + static_cast<float>(t) * (bottom - top);
}

juce::Rectangle<float> FxBands::cellOf(int band) const
{
    const float width = static_cast<float>(getWidth()) / static_cast<float>(cols_);
    const float height = static_cast<float>(getHeight()) / static_cast<float>(rows_);
    return {static_cast<float>(band % cols_) * width, static_cast<float>(band / cols_) * height, width, height};
}

int FxBands::bandAt(juce::Point<float> p) const
{
    const int count = static_cast<int>(values_.size());
    if (count == 0 || p.x < 0.0f || p.y < 0.0f || p.x >= static_cast<float>(getWidth()) || p.y >= static_cast<float>(getHeight())) {
        return -1;
    }
    const float width = static_cast<float>(getWidth()) / static_cast<float>(cols_);
    const float height = static_cast<float>(getHeight()) / static_cast<float>(rows_);
    const int col = std::min(cols_ - 1, static_cast<int>(p.x / width));
    const int row = std::min(rows_ - 1, static_cast<int>(p.y / height));
    const int band = row * cols_ + col;
    return band < count ? band : -1;
}

void FxBands::paint(juce::Graphics& g)
{
    for (std::size_t i = 0; i < values_.size(); ++i) {
        const int band = static_cast<int>(i);
        const auto cell = cellOf(band);
        const bool narrow = cell.getWidth() < kNarrow;
        const float cx = cell.getCentreX();
        const float top = cell.getY() + kTopH + kPad;
        const float bottom = cell.getBottom() - kValueH - kPad;
        const float zeroY = yOf(band, 0.0);
        const float y = yOf(band, values_[i]);

        const juce::Rectangle<float> badge{cx - kBadge / 2.0f, cell.getY() + (kTopH - kBadge) / 2.0f, kBadge, kBadge};
        g.setColour(token(on_ ? "lampada" : "texto-apoio"));
        g.fillEllipse(badge);
        draw::drawText(g, juce::String{band + 1}, badge, fonts::text(narrow ? 9.0f : 11.0f, 700), token("texto-inverso"),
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

        draw::drawText(g, juce::String::fromUTF8(gainText(values_[i]).c_str()),
                       {cell.getX(), cell.getBottom() - kValueH, cell.getWidth(), kValueH},
                       fonts::text(narrow ? 9.0f : 11.0f, 600), token(on_ ? "texto" : "texto-apoio"), juce::Justification::centred);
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
    change(band_, fx::faderGain(startDb_, dy, trackHeight(), e.mods.isShiftDown()), continuing);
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
