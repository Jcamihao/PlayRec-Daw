#include "ui/fx/FxKnob.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

namespace daw::ui {
namespace {
constexpr float kSweep = juce::MathConstants<float>::pi * 0.75f;  // 135 graus para cada lado
constexpr double kDragPixels = 170.0;

float angleOf(double norm) { return -kSweep + 2.0f * kSweep * static_cast<float>(norm); }

juce::String utf8(const std::string& text) { return juce::String::fromUTF8(text.c_str()); }
}  // namespace

FxKnob::FxKnob(const fx::Control& control, bool large) : control_(control), large_(large), value_(control.def)
{
    setWantsKeyboardFocus(true);
    setTitle(juce::String::fromUTF8(control.label));
}

void FxKnob::setValue(double shown)
{
    if (std::abs(shown - value_) > 1e-6) {
        value_ = shown;
        repaint();
    }
}

void FxKnob::setOn(bool on)
{
    if (on != on_) {
        on_ = on;
        repaint();
    }
}

void FxKnob::setDead(bool dead)
{
    if (dead != dead_) {
        dead_ = dead;
        setInterceptsMouseClicks(!dead, false);
        setWantsKeyboardFocus(!dead);
        setAlpha(dead ? 0.35f : 1.0f);
        repaint();
    }
}

void FxKnob::setAutomation(bool automated, double low, double high)
{
    if (automated != automated_ || (automated && (std::abs(low - autoLow_) > 1e-6 || std::abs(high - autoHigh_) > 1e-6))) {
        automated_ = automated;
        autoLow_ = low;
        autoHigh_ = high;
        setDescription(automated ? "Automatizado" : "");
        repaint();
    }
}

juce::Rectangle<float> FxKnob::valueArea() const
{
    const auto w = static_cast<float>(getWidth());
    const auto h = static_cast<float>(getHeight());
    return large_ ? juce::Rectangle<float>{w / 2.0f - 39.0f, h - 31.0f, 78.0f, 22.0f}
                  : juce::Rectangle<float>{2.0f, h - (compact() ? 16.0f : 22.0f), w - 4.0f, compact() ? 15.0f : 18.0f};
}

void FxKnob::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const bool medium = !large_ && !roomy_ && getHeight() >= 106;  // janela do amp
    const float strip = large_ || medium ? 22.0f : (compact() ? 17.0f : 20.0f);
    g.setColour(token("superficie-2"));
    g.fillRect(area);
    g.setColour(token(dragging_ ? "texto" : "controle"));
    g.fillRect(area.withHeight(strip));
    const auto name = juce::String::fromUTF8(!large_ && control_.shortLabel ? control_.shortLabel : control_.label);
    const auto font = fonts::text(medium ? 12.0f : 11.0f, 600);
    auto title = area.withHeight(strip).reduced(3.0f, 0.0f);
    if (automated_) {  // losango antes do nome, os dois centrados juntos
        const float width = std::min(title.getWidth(), font.getStringWidthFloat(name) + 12.0f);
        title = title.withSizeKeepingCentre(width, title.getHeight());
        const auto mark = title.removeFromLeft(12.0f).withSizeKeepingCentre(7.0f, 7.0f);
        juce::Path diamond;
        diamond.addQuadrilateral(mark.getCentreX(), mark.getY(), mark.getRight(), mark.getCentreY(), mark.getCentreX(),
                                 mark.getBottom(), mark.getX(), mark.getCentreY());
        g.setColour(token("lampada"));
        g.fillPath(diamond);
    }
    draw::drawText(g, name, title, font, token(dragging_ ? "texto-inverso" : (on_ ? "texto" : "texto-apoio")),
                   juce::Justification::centred);

    // compacto: o arco ocupa o que sobra entre o nome e o número
    const float room = (area.getHeight() - strip - 16.0f) * 0.5f;
    const float radius = large_ ? 43.0f : roomy_ ? 23.0f : medium ? 24.0f : (compact() ? std::min(17.0f, room - 2.0f) : 17.0f);
    const float cx = area.getCentreX();
    const float cy = large_ ? strip + 64.0f
                     : roomy_ ? strip + (area.getHeight() - strip - 22.0f) * 0.5f + 2.0f
                     : medium ? strip + 35.0f
                     : (compact() ? strip + room + 2.0f : strip + 31.0f);
    const float stroke = large_ ? 10.0f : roomy_ ? 5.5f : medium ? 5.0f : 4.0f;
    const auto arc = [&](float from, float to, juce::Colour colour) {
        juce::Path path;
        path.addCentredArc(cx, cy, radius, radius, 0.0f, from, to, true);
        g.setColour(colour);
        g.strokePath(path, juce::PathStrokeType{stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
    };
    const double norm = fx::toNorm(control_, value_);
    arc(-kSweep, kSweep, token("controle-ativo"));
    const double base = control_.bipolar ? fx::toNorm(control_, 0.0) : 0.0;
    if (std::abs(norm - base) > 0.004) {
        arc(angleOf(std::min(base, norm)), angleOf(std::max(base, norm)), token(on_ ? "lampada" : "texto-desabilitado"));
    }
    const auto at = [&](float angle, float r) {
        return juce::Point<float>{cx + r * std::sin(angle), cy - r * std::cos(angle)};
    };
    if (automated_) {
        juce::Path range;
        const float outer = radius + stroke * (large_ ? 1.0f : 1.1f);
        // faixa sem largura (curva parada) ainda aparece como um ponto
        range.addCentredArc(cx, cy, outer, outer, 0.0f, angleOf(autoLow_), std::max(angleOf(autoHigh_), angleOf(autoLow_) + 0.05f),
                            true);
        g.setColour(token("texto"));
        g.strokePath(range, juce::PathStrokeType{large_ ? 2.5f : 1.5f});
    }
    const float mark = angleOf(fx::toNorm(control_, control_.def));
    g.setColour(token("texto-apoio"));
    g.drawLine({at(mark, radius + stroke * 0.4f), at(mark, radius + stroke * 1.2f)}, large_ ? 3.0f : 1.5f);
    g.setColour(token("texto"));
    g.drawLine({at(angleOf(norm), radius * 0.25f), at(angleOf(norm), radius * 0.7f)}, large_ ? 7.0f : 3.0f);

    const auto box = valueArea();
    if (large_) {
        g.setColour(token("visor"));
        g.fillRoundedRectangle(box, 2.0f);
    }
    if (editor_ == nullptr) {
        draw::drawText(g, dead_ ? utf8("\xe2\x80\x93") : utf8(fx::format(control_.unit, value_, control_.bipolar)), box,
                       medium ? fonts::number(18.0f) : fonts::text(13.0f, 600),
                       token(on_ ? "visor-texto" : "texto-apoio"),
                       juce::Justification::centred);
    }
    if (hasKeyboardFocus(false)) {
        g.setColour(token("foco"));
        g.drawRect(area, 1.0f);
    }
}

void FxKnob::change(double shown, bool continuing)
{
    setValue(shown);
    if (onSet) {
        onSet(shown, continuing);
    }
}

void FxKnob::mouseDown(const juce::MouseEvent&)
{
    moved_ = false;
    startNorm_ = fx::toNorm(control_, value_);
}

void FxKnob::mouseDrag(const juce::MouseEvent& e)
{
    const int dy = -e.getDistanceFromDragStartY();
    if (!moved_ && std::abs(dy) < 2) {
        return;
    }
    const bool continuing = moved_;
    moved_ = true;
    dragging_ = true;
    const double fine = e.mods.isShiftDown() ? 0.15 : 1.0;
    change(fx::fromNorm(control_, startNorm_ + dy / kDragPixels * fine), continuing);
    repaint();
}

void FxKnob::mouseUp(const juce::MouseEvent& e)
{
    if (moved_) {
        dragging_ = false;
        repaint();
        if (onGestureEnd) {
            onGestureEnd();
        }
    } else if (e.getNumberOfClicks() == 1 && valueArea().contains(e.position)) {
        edit();
    }
}

void FxKnob::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (!valueArea().contains(e.position)) {
        change(control_.def, false);
        if (onGestureEnd) {
            onGestureEnd();
        }
    }
}

bool FxKnob::keyPressed(const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    const int step = code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey  ? 1
                     : code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey ? -1
                                                                                          : 0;
    if (step == 0 || key.getModifiers().isCtrlDown() || key.getModifiers().isAltDown()) {
        return false;  // atalhos e Esc sobem para a janela
    }
    const double size = key.getModifiers().isShiftDown() ? 0.002 : 0.01;
    change(fx::fromNorm(control_, fx::toNorm(control_, value_) + step * size), false);
    if (onGestureEnd) {
        onGestureEnd();
    }
    return true;
}

void FxKnob::edit()
{
    editor_ = std::make_unique<juce::TextEditor>();
    editor_->setFont(fonts::text(13.0f, 600));
    editor_->setJustification(juce::Justification::centred);
    editor_->setColour(juce::TextEditor::backgroundColourId, token("visor"));
    editor_->setColour(juce::TextEditor::textColourId, token("visor-texto"));
    editor_->setColour(juce::TextEditor::outlineColourId, token("foco"));
    editor_->setText(utf8(fx::format(control_.unit, value_, control_.bipolar)), false);
    editor_->setSelectAllWhenFocused(true);
    editor_->onReturnKey = [this] { commit(true); };
    editor_->onEscapeKey = [this] { commit(false); };
    editor_->onFocusLost = [this] { commit(true); };
    addAndMakeVisible(*editor_);
    editor_->setBounds(valueArea().toNearestInt());
    editor_->grabKeyboardFocus();
    repaint();
}

void FxKnob::commit(bool accept)
{
    if (editor_ == nullptr) {
        return;
    }
    const auto text = editor_->getText().toStdString();
    // O editor é quem está chamando: morre depois.
    editor_->onFocusLost = nullptr;
    editor_->setVisible(false);
    juce::MessageManager::callAsync([old = std::shared_ptr<juce::TextEditor>(std::move(editor_))] {});
    if (const auto parsed = fx::parse(control_.unit, text); accept && parsed) {
        const double shown = std::clamp(*parsed, control_.min, control_.max);
        if (std::abs(shown - value_) > 1e-6) {
            change(shown, false);
            if (onGestureEnd) {
                onGestureEnd();
            }
        }
    }
    repaint();
}
}  // namespace daw::ui
