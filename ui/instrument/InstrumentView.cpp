#include "ui/instrument/InstrumentView.h"

#include "engine/Backend.h"
#include "ui/instrument/SwapIcon.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

namespace daw::ui {
namespace {
constexpr float kCardHeader = 27.0f;
constexpr float kWindowHeader = 30.0f;
}  // namespace

InstrumentView::InstrumentView(Backend& backend, Id id, bool window, int cardWidth, const char* title)
    : backend_(backend), id_(id), window_(window), cardWidth_(cardWidth), title_(juce::String::fromUTF8(title))
{
    setWantsKeyboardFocus(true);
    startTimerHz(30);
}

void InstrumentView::setTrack(const juce::String& label, juce::Colour fill, juce::Colour ink)
{
    trackLabel_ = label;
    trackFill_ = fill;
    trackInk_ = ink;
    repaint();
}

std::unique_ptr<FxKnob> InstrumentView::makeKnob(const fx::Control& control)
{
    auto knob = std::make_unique<FxKnob>(control, false);
    if (window_) {
        knob->setRoomy();
    }
    knob->onGestureEnd = [this] { changed(); };
    addAndMakeVisible(*knob);
    return knob;
}

void InstrumentView::report(const daw::Status& status)
{
    if (!status.ok() && onStatus) {
        onStatus(status);
    }
}

void InstrumentView::changed()
{
    refresh();
    if (onChanged) {
        onChanged();
    }
}

std::string InstrumentView::signature() const
{
    std::string s = std::to_string(info_.enabled) + std::to_string(info_.busy) + std::to_string(static_cast<int>(info_.state))
                    + std::to_string(info_.progress) + std::to_string(info_.bytes) + info_.sfz.string();
    for (const auto& pad : info_.pads) {
        s += pad.file.string() + ";" + std::to_string(pad.volume) + std::to_string(pad.pan) + std::to_string(pad.tune)
             + std::to_string(pad.mute) + std::to_string(pad.missing) + std::to_string(pad.revision);
    }
    for (const double value : info_.values) {
        s += std::to_string(value);
    }
    for (const bool note : playing_) {
        s += note ? '1' : '0';
    }
    return s;
}

bool InstrumentView::refresh()
{
    const auto info = backend_.instruments().info(id_);
    if (!info.ok()) {
        return false;
    }
    info_ = info.value();
    playing_ = backend_.instruments().playing(id_);
    signature_ = signature();
    refreshBody();
    repaint();
    return true;
}

void InstrumentView::timerCallback()
{
    if (!isShowing()) {
        return;
    }
    const auto info = backend_.instruments().info(id_);
    if (!info.ok()) {
        if (onClose) {
            onClose();
        }
        return;
    }
    info_ = info.value();
    playing_ = backend_.instruments().playing(id_);
    if (auto next = signature(); next != signature_) {
        signature_ = std::move(next);
        refreshBody();
        repaint();
    }
}

juce::Rectangle<float> InstrumentView::powerArea() const
{
    return window_ ? juce::Rectangle<float>{8.0f, 37.0f, 96.0f, 24.0f} : juce::Rectangle<float>{4.0f, 3.0f, 20.0f, 21.0f};
}

juce::Rectangle<float> InstrumentView::menuArea() const
{
    const auto w = static_cast<float>(getWidth());
    return window_ ? juce::Rectangle<float>{w - 37.0f, 37.0f, 28.0f, 24.0f} : juce::Rectangle<float>{w - 26.0f, 3.0f, 22.0f, 21.0f};
}

juce::Rectangle<float> InstrumentView::openArea() const
{
    return {static_cast<float>(getWidth()) - 52.0f, 3.0f, 22.0f, 21.0f};
}

juce::Rectangle<float> InstrumentView::swapArea() const
{
    return {static_cast<float>(getWidth()) - 78.0f, 3.0f, 22.0f, 21.0f};
}

juce::Rectangle<float> InstrumentView::closeArea() const
{
    return {static_cast<float>(getWidth()) - 32.0f, 3.0f, 28.0f, 24.0f};
}

juce::Rectangle<float> InstrumentView::defaultsArea() const
{
    return {static_cast<float>(getWidth()) - 154.0f, 37.0f, 112.0f, 24.0f};
}

void InstrumentView::paintButton(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool strong)
{
    g.setColour(token(strong ? "controle-ativo" : "controle"));
    g.fillRoundedRectangle(r, 1.5f);
    draw::drawText(g, text, r, fonts::text(12.0f, 600), token("texto"), juce::Justification::centred);
}

void InstrumentView::paintChevron(juce::Graphics& g, juce::Rectangle<float> r, bool right)
{
    const auto c = r.getCentre();
    const float x = right ? 1.5f : -1.5f;
    juce::Path path;
    path.startNewSubPath(c.x - x, c.y - 3.0f);
    path.lineTo(c.x + x, c.y);
    path.lineTo(c.x - x, c.y + 3.0f);
    g.setColour(token("texto"));
    g.strokePath(path, juce::PathStrokeType{1.6f});
}

void InstrumentView::paintDashed(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, float thickness)
{
    juce::Path frame, dashed;
    frame.addRoundedRectangle(r.reduced(thickness * 0.5f), 2.0f);
    const float dashes[] = {4.0f, 3.0f};
    juce::PathStrokeType{thickness}.createDashedStroke(dashed, frame, dashes, 2);
    g.setColour(colour);
    g.fillPath(dashed);
}

void InstrumentView::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const bool on = info_.enabled;
    g.setColour(token(window_ ? "superficie" : "visor"));
    g.fillRect(bounds);
    g.setColour(token(window_ ? "controle" : "controle-ativo"));
    g.fillRect(bounds.withHeight(window_ ? kWindowHeader : kCardHeader));
    const auto dots = utf8("\xc2\xb7\xc2\xb7\xc2\xb7");

    if (window_) {
        const auto chipFont = fonts::text(12.0f, 700);
        const float chipW = chipFont.getStringWidthFloat(trackLabel_) + 14.0f;
        const juce::Rectangle<float> chip{8.0f, 5.0f, chipW, 20.0f};
        g.setColour(trackFill_);
        g.fillRect(chip);
        draw::drawText(g, trackLabel_, chip, chipFont, trackInk_, juce::Justification::centred);
        draw::drawText(g, title_, {chip.getRight() + 9.0f, 0.0f, 300.0f, kWindowHeader}, fonts::title(15.0f), token("texto"),
                       juce::Justification::centredLeft);
        const auto cross = closeArea().withSizeKeepingCentre(7.0f, 7.0f);
        g.setColour(token("texto"));
        g.drawLine({cross.getTopLeft(), cross.getBottomRight()}, 1.6f);
        g.drawLine({cross.getTopRight(), cross.getBottomLeft()}, 1.6f);

        const auto power = powerArea();
        g.setColour(token(on ? "ligado" : "controle"));
        g.fillRoundedRectangle(power, 1.5f);
        g.setColour(token(on ? "lampada" : "controle-ativo"));
        g.fillRect(power.withTop(power.getBottom() - 2.0f));
        const auto ink = token(on ? "ligado-texto" : "texto");
        const juce::Rectangle<float> dot{power.getX() + 21.0f, power.getCentreY() - 5.5f, 11.0f, 11.0f};
        g.setColour(ink);
        on ? g.fillEllipse(dot) : g.drawEllipse(dot.reduced(1.0f), 2.0f);
        draw::drawText(g, on ? "Ligado" : "Desligado", power.withTrimmedLeft(39.0f), fonts::text(12.0f, 600), ink,
                       juce::Justification::centredLeft);
        paintButton(g, defaultsArea(), utf8("Voltar ao padr\xc3\xa3o"));
        paintButton(g, menuArea(), dots);
        g.setColour(token("texto-apoio"));
        const juce::Rectangle<float> footer{10.0f, bounds.getBottom() - 27.0f, bounds.getWidth() - 20.0f, 26.0f};
        draw::drawText(g, footerText(), footer.withTrimmedRight(160.0f), fonts::text(12.0f, 400), token("texto-apoio"),
                       juce::Justification::centredLeft);
        draw::drawText(g, footerSide(), footer, fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centredRight);
    } else {
        g.setColour(token(on ? "lampada" : "texto-apoio"));
        const juce::Rectangle<float> dot{8.0f, 7.5f, 12.0f, 12.0f};
        on ? g.fillEllipse(dot) : g.drawEllipse(dot.reduced(0.5f), 1.5f);
        draw::drawText(g, title_, {30.0f, 0.0f, 200.0f, kCardHeader}, fonts::text(13.0f, 700), token("texto"),
                       juce::Justification::centredLeft);
        if (!on) {
            const float x = 30.0f + fonts::text(13.0f, 700).getStringWidthFloat(title_) + 8.0f;
            draw::drawText(g, "Desligado", {x, 0.0f, 80.0f, kCardHeader}, fonts::text(12.0f, 600), token("texto"),
                           juce::Justification::centredLeft);
        }
        g.setColour(token("texto"));
        const auto icon = openArea().withSizeKeepingCentre(12.0f, 10.0f);
        g.drawRect(icon, 1.3f);
        g.fillRect(icon.withHeight(3.0f));
        draw::drawText(g, dots, menuArea(), fonts::text(13.0f, 700), token("texto"), juce::Justification::centred);
        drawSwapIcon(g, swapArea(), token("texto"));
    }
    paintBody(g);
    g.setColour(token("controle-ativo"));
    g.drawRect(bounds, 1.0f);
}

void InstrumentView::showMenu()
{
    juce::PopupMenu menu;
    menu.addItem(1, utf8("Voltar ao padr\xc3\xa3o"));
    menu.addItem(2, "Remover instrumento");
    menu.showMenuAsync({}, [safe = juce::Component::SafePointer<InstrumentView>(this)](int choice) {
        if (safe == nullptr || choice == 0) {
            return;
        }
        if (choice == 1) {
            safe->report(safe->backend_.instruments().resetDefaults(safe->id_));
            safe->changed();
        } else {
            const auto status = safe->backend_.instruments().remove(safe->id_);
            safe->report(status);
            if (safe->onChanged) {
                safe->onChanged();
            }
        }
    });
}

void InstrumentView::mouseDown(const juce::MouseEvent& e)
{
    dragging_ = false;
    const auto p = e.position;
    if (powerArea().contains(p)) {
        report(backend_.instruments().setEnabled(id_, !info_.enabled));
        changed();
        return;
    }
    if (menuArea().contains(p)) {
        showMenu();
        return;
    }
    if (window_ && closeArea().contains(p)) {
        if (onClose) {
            onClose();
        }
        return;
    }
    if (window_ && defaultsArea().contains(p)) {
        report(backend_.instruments().resetDefaults(id_));
        changed();
        return;
    }
    if (!window_ && swapArea().contains(p)) {
        if (onSwap) {
            onSwap(swapArea().getBottomLeft().toInt().translated(0, 3));
        }
        return;
    }
    if (!window_ && openArea().contains(p)) {
        if (onOpen) {
            onOpen();
        }
        return;
    }
    if (bodyMouseDown(e)) {
        return;
    }
    if (window_ && p.y < kWindowHeader) {
        dragging_ = true;
        dragger_.startDraggingComponent(this, e);
    }
}

void InstrumentView::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging_) {
        dragger_.dragComponent(this, e, nullptr);
    }
}

void InstrumentView::mouseUp(const juce::MouseEvent&)
{
    dragging_ = false;
    bodyMouseUp();
}

bool InstrumentView::keyPressed(const juce::KeyPress& key)
{
    if (window_ && key == juce::KeyPress::escapeKey && onClose) {
        onClose();
        return true;
    }
    return false;
}

bool InstrumentView::isInterestedInFileDrag(const juce::StringArray& files)
{
    return std::any_of(files.begin(), files.end(), [this](const juce::String& name) { return acceptsFile(juce::File{name}); });
}

void InstrumentView::fileDragMove(const juce::StringArray&, int x, int y) { dragOver({x, y}); }

void InstrumentView::fileDragExit(const juce::StringArray&) { dragEnd(); }

void InstrumentView::filesDropped(const juce::StringArray& files, int x, int y)
{
    dragEnd();
    for (const auto& name : files) {
        const juce::File file{name};
        if (acceptsFile(file)) {
            dropFile(file, {x, y});
            return;
        }
    }
}
}  // namespace daw::ui
