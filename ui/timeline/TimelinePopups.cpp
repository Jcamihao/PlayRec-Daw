#include "ui/timeline/TimelinePopups.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>
#include <deque>
#include <iterator>

namespace daw::ui {
using namespace draw;

namespace {
std::deque<juce::Colour> gRecents;  // cores aplicadas nesta sessão (mais recente primeiro)

void remember(juce::Colour colour)
{
    gRecents.erase(std::remove_if(gRecents.begin(), gRecents.end(), [colour](const juce::Colour& c) { return c.getARGB() == colour.getARGB(); }),
                   gRecents.end());
    gRecents.push_front(colour);
    while (gRecents.size() > 6) {
        gRecents.pop_back();
    }
}
}  // namespace

MenuPanel::MenuPanel(std::vector<Item> items, float width) : items_(std::move(items)), width_(width)
{
    setSize(static_cast<int>(width_), static_cast<int>(12.0f + static_cast<float>(items_.size()) * 34.0f - 2.0f));
}

void MenuPanel::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 5.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(box.reduced(0.5f), 5.0f, 1.0f);
    for (std::size_t index = 0; index < items_.size(); ++index) {
        const auto& item = items_[index];
        const juce::Rectangle<float> area{6.0f, 6.0f + static_cast<float>(index) * 34.0f, width_ - 12.0f, 32.0f};
        if (static_cast<int>(index) == hover_ && item.enabled) {
            g.setColour(token("controle-ativo"));
            g.fillRoundedRectangle(area, 3.0f);
        }
        const auto ink = item.enabled ? token("texto") : token("texto-desabilitado");
        drawText(g, item.label, area.reduced(10.0f, 0.0f), fonts::text(14.0f, 500), ink, juce::Justification::centredLeft);
        if (item.note.isNotEmpty()) {
            drawText(g, item.note, area.reduced(10.0f, 0.0f), fonts::number(16.0f, 500), token("texto-apoio"),
                     juce::Justification::centredRight);
        }
    }
}

int MenuPanel::itemAt(juce::Point<float> at) const
{
    for (std::size_t index = 0; index < items_.size(); ++index) {
        const juce::Rectangle<float> area{6.0f, 6.0f + static_cast<float>(index) * 34.0f, width_ - 12.0f, 32.0f};
        if (area.contains(at)) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

void MenuPanel::mouseMove(const juce::MouseEvent& e)
{
    const int hover = itemAt(e.position);
    if (hover != hover_) {
        hover_ = hover;
        repaint();
    }
}

void MenuPanel::mouseExit(const juce::MouseEvent&)
{
    hover_ = -1;
    repaint();
}

void MenuPanel::mouseUp(const juce::MouseEvent& e)
{
    const int index = itemAt(e.position);
    if (index < 0 || !items_[static_cast<std::size_t>(index)].enabled) {
        return;
    }
    const auto item = items_[static_cast<std::size_t>(index)];
    if (onDone && !item.keepOpen) {
        onDone();  // assíncrono: o painel só sai depois deste clique
    }
    if (item.action) {
        item.action();
    }
}

ColourPicker::ColourPicker(juce::String title, std::optional<juce::Colour> current, bool clip,
                           std::function<void(std::optional<juce::Colour>)> onPick)
    : title_(std::move(title)), current_(current), clip_(clip), onPick_(std::move(onPick))
{
    if (current_) {
        current_->getHSB(hue_, sat_, val_);
    }
    setSize(kWidth, clip_ ? 428 : 386);
    hex_ = std::make_unique<juce::TextEditor>();
    hex_->setFont(fonts::number(14.0f, 500));
    hex_->setColour(juce::TextEditor::backgroundColourId, token("visor"));
    hex_->setColour(juce::TextEditor::textColourId, token("visor-texto"));
    hex_->setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    hex_->setColour(juce::TextEditor::focusedOutlineColourId, token("selecao"));
    hex_->setBounds(12, 344, 146, 30);
    hex_->setText(juce::String{hexOf(free())}.toUpperCase(), false);
    hex_->onReturnKey = [this] { setFromHex(hex_->getText()); };
    hex_->onFocusLost = [this] { setFromHex(hex_->getText()); };
    addAndMakeVisible(*hex_);
}

juce::Colour ColourPicker::free() const
{
    return juce::Colour::fromHSV(hue_, sat_, val_, 1.0f);
}

void ColourPicker::setFromHex(const juce::String& text)
{
    auto clean = text.trim();
    if (clean.startsWithChar('#')) {
        clean = clean.substring(1);
    }
    if (clean.length() != 6 || !clean.containsOnly("0123456789abcdefABCDEF")) {
        hex_->setText(juce::String{hexOf(free())}.toUpperCase(), false);
        return;
    }
    const auto colour = juce::Colour::fromString("ff" + clean);
    colour.getHSB(hue_, sat_, val_);
    hex_->setText(juce::String{hexOf(free())}.toUpperCase(), false);
    repaint();
}

juce::Rectangle<float> ColourPicker::swatch(int index) const
{
    const float column = static_cast<float>(index % 8);
    const float row = static_cast<float>(index / 8);
    return {12.0f + column * 34.0f, 47.0f + row * 32.0f, 30.0f, 28.0f};
}

juce::Rectangle<float> ColourPicker::recentSwatch(int index) const
{
    return {12.0f + static_cast<float>(index) * 34.0f, 169.0f, 30.0f, 28.0f};
}

juce::Rectangle<float> ColourPicker::saturation() const
{
    return {12.0f, 230.0f, 274.0f, 84.0f};
}

juce::Rectangle<float> ColourPicker::hue() const
{
    return {12.0f, 322.0f, 274.0f, 14.0f};
}

juce::Rectangle<float> ColourPicker::applyButton() const
{
    return {166.0f, 344.0f, 121.0f, 30.0f};
}

juce::Rectangle<float> ColourPicker::backButton() const
{
    return {12.0f, 385.0f, 276.0f, 30.0f};
}

juce::Rectangle<float> ColourPicker::closeButton() const
{
    return {264.0f, 12.0f, 24.0f, 24.0f};
}

void ColourPicker::pick(std::optional<juce::Colour> colour)
{
    if (colour) {
        remember(*colour);
        current_ = colour;
    } else {
        current_.reset();
    }
    if (onPick_) {
        onPick_(colour);
    }
}

void ColourPicker::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 5.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(box.reduced(0.5f), 5.0f, 1.0f);
    drawText(g, title_, {12.0f, 12.0f, 240.0f, 24.0f}, fonts::title(15.0f), token("texto"), juce::Justification::centredLeft);

    // fechar (X)
    const auto close = closeButton();
    juce::Path cross;
    cross.startNewSubPath(close.getCentreX() - 3.0f, close.getCentreY() - 3.0f);
    cross.lineTo(close.getCentreX() + 3.0f, close.getCentreY() + 3.0f);
    cross.startNewSubPath(close.getCentreX() + 3.0f, close.getCentreY() - 3.0f);
    cross.lineTo(close.getCentreX() - 3.0f, close.getCentreY() + 3.0f);
    drawKey(g, close, token("controle"));
    g.setColour(token("texto"));
    g.strokePath(cross, juce::PathStrokeType{1.6f});

    // paleta do tema, com marca na cor atual
    for (int index = 0; index < 24; ++index) {
        const auto area = swatch(index);
        const auto colour = token("paleta-" + juce::String(index + 1));
        g.setColour(colour);
        g.fillRoundedRectangle(area, 2.0f);
        if (current_ && current_->getARGB() == colour.getARGB()) {
            g.setColour(token("selecao"));
            g.drawRoundedRectangle(area.reduced(1.0f), 2.0f, 2.0f);
            juce::Path check;
            check.startNewSubPath(area.getCentreX() - 3.5f, area.getCentreY() + 0.3f);
            check.lineTo(area.getCentreX() - 1.0f, area.getCentreY() + 2.8f);
            check.lineTo(area.getCentreX() + 3.7f, area.getCentreY() - 2.5f);
            g.setColour(token("paleta-" + juce::String(index + 1) + "-texto"));
            g.strokePath(check, juce::PathStrokeType{2.0f});
        }
    }

    // recentes
    drawText(g, "Recentes", {12.0f, 150.0f, 200.0f, 16.0f}, fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
    int shown = 0;
    for (const auto& colour : gRecents) {
        g.setColour(colour);
        g.fillRoundedRectangle(recentSwatch(shown), 2.0f);
        ++shown;
    }

    // cor livre
    drawText(g, "Cor livre, igual em todos os temas", {12.0f, 208.0f, 274.0f, 16.0f}, fonts::text(12.0f, 400), token("texto-apoio"),
             juce::Justification::centredLeft);
    const auto sv = saturation();
    g.setColour(juce::Colour::fromHSV(hue_, 1.0f, 1.0f, 1.0f));
    g.fillRect(sv);
    g.setGradientFill(juce::ColourGradient{juce::Colours::white, sv.getX(), sv.getY(), juce::Colours::transparentWhite, sv.getRight(), sv.getY(), false});
    g.fillRect(sv);
    g.setGradientFill(juce::ColourGradient{juce::Colours::transparentBlack, sv.getX(), sv.getY(), juce::Colours::black, sv.getX(), sv.getBottom(), false});
    g.fillRect(sv);
    const float knobX = sv.getX() + sat_ * sv.getWidth();
    const float knobY = sv.getY() + (1.0f - val_) * sv.getHeight();
    g.setColour(token("selecao"));
    g.drawEllipse(knobX - 6.0f, knobY - 6.0f, 12.0f, 12.0f, 2.0f);

    const auto bar = hue();
    juce::ColourGradient rainbow{juce::Colours::red, bar.getX(), bar.getY(), juce::Colours::red, bar.getRight(), bar.getY(), false};
    for (int stop = 1; stop < 6; ++stop) {
        rainbow.addColour(stop / 6.0, juce::Colour::fromHSV(static_cast<float>(stop) / 6.0f, 1.0f, 1.0f, 1.0f));
    }
    g.setGradientFill(rainbow);
    g.fillRect(bar);
    g.setColour(token("selecao"));
    g.fillRect(bar.getX() + hue_ * bar.getWidth() - 1.5f, bar.getY() - 2.0f, 3.0f, bar.getHeight() + 4.0f);

    // cor livre aplicada pelo botão, com a moldura do valor digitado
    const auto apply = applyButton();
    const auto applied = free();
    g.setColour(applied);
    g.fillRoundedRectangle(apply, 3.0f);
    drawText(g, "Texto e onda", apply, fonts::text(12.0f, 700), token(applied.getPerceivedBrightness() > 0.5f ? "cor-texto-escuro" : "cor-texto-claro"),
             juce::Justification::centred);
    g.setColour(token("borda"));
    g.drawRoundedRectangle(hex_->getBounds().toFloat(), 2.0f, 1.0f);

    if (clip_) {
        const auto back = backButton();
        g.setColour(token("controle"));
        g.fillRoundedRectangle(back, 3.0f);
        drawText(g, juce::String::fromUTF8("Voltar \xc3\xa0 cor da faixa"), back, fonts::text(12.0f, 600), token("texto"),
                 juce::Justification::centred);
    }
}

void ColourPicker::mouseDown(const juce::MouseEvent& e)
{
    if (closeButton().expanded(4.0f).contains(e.position)) {
        if (onDone) {
            juce::MessageManager::callAsync([done = onDone] { done(); });
        }
        return;
    }
    if (clip_ && backButton().contains(e.position)) {
        pick(std::nullopt);
        return;
    }
    if (applyButton().contains(e.position)) {
        pick(free());
        return;
    }
    for (int index = 0; index < 24; ++index) {
        if (swatch(index).contains(e.position)) {
            pick(token("paleta-" + juce::String(index + 1)));
            return;
        }
    }
    for (int index = 0; index < static_cast<int>(gRecents.size()); ++index) {
        if (recentSwatch(index).contains(e.position)) {
            pick(*std::next(gRecents.begin(), index));
            return;
        }
    }
    if (saturation().contains(e.position)) {
        drag_ = 1;
    } else if (hue().expanded(0.0f, 4.0f).contains(e.position)) {
        drag_ = 2;
    }
    mouseDrag(e);
}

void ColourPicker::mouseDrag(const juce::MouseEvent& e)
{
    if (drag_ == 1) {
        const auto sv = saturation();
        sat_ = std::clamp((e.position.x - sv.getX()) / sv.getWidth(), 0.0f, 1.0f);
        val_ = std::clamp(1.0f - (e.position.y - sv.getY()) / sv.getHeight(), 0.0f, 1.0f);
    } else if (drag_ == 2) {
        hue_ = std::clamp((e.position.x - hue().getX()) / hue().getWidth(), 0.0f, 1.0f);
    } else {
        return;
    }
    hex_->setText(juce::String{hexOf(free())}.toUpperCase(), false);
    repaint();
}
}  // namespace daw::ui
