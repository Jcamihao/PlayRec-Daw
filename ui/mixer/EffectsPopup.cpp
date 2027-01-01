#include "ui/mixer/EffectsPopup.h"

#include "engine/Backend.h"
#include "ui/chain/ChainOrder.h"
#include "ui/mixer/MixerPaint.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>

namespace daw::ui {
using draw::drawText;

namespace {
constexpr int kWidth = 232;
constexpr int kHeaderH = 29;
constexpr int kRowH = 28;
constexpr int kSepH = 9;
constexpr int kPad = 4;
constexpr int kDotHit = 40;  // até aqui o clique é no ponto liga/desliga
}  // namespace

EffectsPopup::EffectsPopup(Backend& backend, Id track, juce::String title)
    : backend_(backend), track_(track), title_(std::move(title))
{
    setWantsKeyboardFocus(true);
    reload();
}

void EffectsPopup::reload()
{
    const auto list = backend_.effects().list(track_);
    effects_ = list.ok() ? list.value() : std::vector<EffectInfo>{};
}

void EffectsPopup::showOver(juce::Component& parent, juce::Rectangle<int> anchor)
{
    anchor_ = anchor;
    setBounds(parent.getLocalBounds());
    parent.addAndMakeVisible(this);
    toFront(true);
    grabKeyboardFocus();
}

juce::Rectangle<int> EffectsPopup::panelBounds() const
{
    const int height = kHeaderH + kPad + kRowH * (static_cast<int>(effects_.size()) + 2) + kSepH + kPad;
    const int x = std::clamp(anchor_.getX(), 4, std::max(4, getWidth() - kWidth - 4));
    const int above = anchor_.getY() - 4 - height;
    const int y = above >= 4 ? above : std::max(4, std::min(anchor_.getBottom() + 4, getHeight() - height - 4));
    return {x, y, kWidth, height};
}

juce::Rectangle<int> EffectsPopup::rowBounds(int index) const
{
    const auto panel = panelBounds();
    const int count = static_cast<int>(effects_.size());
    const int y = panel.getY() + kHeaderH + kPad + index * kRowH + (index >= count ? kSepH : 0);
    return {panel.getX(), y, panel.getWidth(), kRowH};
}

int EffectsPopup::rowAt(juce::Point<int> point) const
{
    for (int i = 0; i < static_cast<int>(effects_.size()) + 2; ++i) {
        if (rowBounds(i).contains(point)) {
            return i;
        }
    }
    return -1;
}

void EffectsPopup::paint(juce::Graphics& g)
{
    reload();
    const auto panel = panelBounds().toFloat();
    const int count = static_cast<int>(effects_.size());
    g.setColour(token("superficie-2"));
    g.fillRect(panel);

    const auto header = panel.withHeight(static_cast<float>(kHeaderH));
    g.setColour(token("texto"));
    g.fillRect(header);
    drawText(g, title_, header.reduced(10.0f, 0.0f), fonts::text(12.0f, 700), token("texto-inverso"),
             juce::Justification::centredLeft);
    drawText(g, juce::String(count) + (count == 1 ? " efeito" : " efeitos"), header.reduced(10.0f, 0.0f),
             fonts::text(12.0f, 600), token("texto-inverso"), juce::Justification::centredRight);
    g.setColour(token("controle-ativo"));
    g.drawRect(panel, 1.0f);

    const auto grip = [&g](float x, float cy, juce::Colour colour) {
        g.setColour(colour);
        for (int column = 0; column < 2; ++column) {
            for (int line = -1; line <= 1; ++line) {
                g.fillEllipse(x + static_cast<float>(column) * 4.0f, cy + static_cast<float>(line) * 4.0f - 1.0f, 2.0f, 2.0f);
            }
        }
    };

    for (int i = 0; i < count; ++i) {
        const auto& effect = effects_[static_cast<std::size_t>(i)];
        const auto row = rowBounds(i).toFloat();
        grip(row.getX() + 10.0f, row.getCentreY(), token("texto-apoio"));
        g.setColour(token(effect.enabled ? "lampada" : "controle-ativo"));
        g.fillEllipse(row.getX() + 26.0f, row.getCentreY() - 6.0f, 12.0f, 12.0f);
        drawText(g, mixer::effectTitle(effect), row.withTrimmedLeft(48.0f).withTrimmedRight(34.0f), fonts::text(13.0f, 700),
                 token(effect.enabled ? "texto" : "texto-desabilitado"), juce::Justification::centredLeft);
        const juce::Rectangle<float> window{row.getRight() - 25.0f, row.getCentreY() - 5.0f, 11.0f, 10.0f};
        g.setColour(token("texto-apoio"));
        g.drawRect(window, 1.0f);
        g.fillRect(window.withHeight(3.0f));
    }

    g.setColour(token("controle-ativo"));
    g.fillRect(panel.getX() + 10.0f, static_cast<float>(rowBounds(count).getY() - kSepH / 2), panel.getWidth() - 20.0f, 1.0f);
    const auto action = [&](int index, const char* mark, const char* label) {
        const auto row = rowBounds(index).toFloat();
        drawText(g, mark, row.withTrimmedLeft(10.0f).withWidth(24.0f), fonts::text(13.0f, 600), token("texto-apoio"),
                 juce::Justification::centred);
        drawText(g, label, row.withTrimmedLeft(40.0f), fonts::text(13.0f, 700), token("texto"),
                 juce::Justification::centredLeft);
    };
    action(count, "+", "Inserir efeito");
    action(count + 1, "", "Ver na cadeia de plugins");
    // ícone de cadeia: duas peças ligadas
    const float cy = static_cast<float>(rowBounds(count + 1).getCentreY());
    g.setColour(token("texto-apoio"));
    g.drawRect(panel.getX() + 15.0f, cy - 4.0f, 5.0f, 8.0f, 1.0f);
    g.drawRect(panel.getX() + 24.0f, cy - 4.0f, 5.0f, 8.0f, 1.0f);
    g.fillRect(panel.getX() + 20.0f, cy - 0.5f, 4.0f, 1.0f);

    if (dragging_ && pressed_ >= 0 && pressed_ < count) {
        mixer::drawEffectChip(g, pointer_.toFloat(), mixer::effectTitle(effects_[static_cast<std::size_t>(pressed_)]));
    }
}

void EffectsPopup::mouseDown(const juce::MouseEvent& event)
{
    reload();
    dragging_ = false;
    pressed_ = rowAt(event.getPosition());
    if (!panelBounds().contains(event.getPosition()) && onDismiss) {
        onDismiss();
    }
}

void EffectsPopup::mouseDrag(const juce::MouseEvent& event)
{
    if (pressed_ < 0 || pressed_ >= static_cast<int>(effects_.size())) {
        return;
    }
    dragging_ = dragging_ || event.getDistanceFromDragStart() > 4;
    pointer_ = event.getPosition();
    repaint();
}

void EffectsPopup::mouseUp(const juce::MouseEvent& event)
{
    const int from = pressed_;
    const bool dragged = dragging_;
    pressed_ = -1;
    dragging_ = false;
    repaint();
    const int count = static_cast<int>(effects_.size());
    if (dragged) {
        if (!panelBounds().contains(event.getPosition())) {
            return;  // solto fora: nada muda
        }
        const std::vector<int> heights(effects_.size(), kRowH);
        const int to = chainorder::dropIndex(heights, 0, rowBounds(0).getY(), from, event.getPosition().y);
        if (to >= 0 && to != from) {
            const auto status = backend_.effects().move(effects_[static_cast<std::size_t>(from)].id, to);
            if (onStatus) {
                onStatus(status);
            }
            if (onChanged) {
                onChanged();
            }
        }
        return;
    }
    if (from < 0 || from != rowAt(event.getPosition())) {
        return;
    }
    // os callbacks podem fechar esta janela: são a última coisa feita
    if (from == count) {
        if (onAdd) {
            onAdd();
        }
    } else if (from == count + 1) {
        if (onChain) {
            onChain();
        }
    } else if (const auto& effect = effects_[static_cast<std::size_t>(from)];
               event.getPosition().x - panelBounds().getX() < kDotHit && event.getPosition().x - panelBounds().getX() >= 20) {
        const auto status = backend_.effects().setEnabled(effect.id, !effect.enabled);
        if (onStatus) {
            onStatus(status);
        }
        if (onChanged) {
            onChanged();
        }
    } else if (onOpen) {
        onOpen(effect.id);
    }
}

bool EffectsPopup::keyPressed(const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey) {
        return false;
    }
    if (dragging_) {
        dragging_ = false;
        pressed_ = -1;
        repaint();
    } else if (onDismiss) {
        onDismiss();
    }
    return true;
}
}  // namespace daw::ui
