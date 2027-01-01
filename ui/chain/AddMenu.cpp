#include "ui/chain/AddMenu.h"

#include "engine/Backend.h"
#include "ui/fx/FxView.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>
#include <string>

namespace daw::ui {
namespace {
constexpr int kWidth = 258;
constexpr int kPad = 5;
constexpr int kHeaderH = 26;
constexpr int kRowH = 28;

// Categoria mostrada à direita do nome (desenho: Efeitos do PlayRec).
juce::String categoryOf(EffectKind kind)
{
    switch (kind) {
        case EffectKind::compressor: return juce::String::fromUTF8("Dinâmica");
        case EffectKind::delay: return juce::String::fromUTF8("Tempo");
        case EffectKind::eq:
        case EffectKind::eq3:
        case EffectKind::eq5:
        case EffectKind::eq8:
        case EffectKind::geq10:
        case EffectKind::geq15:
        case EffectKind::geq31: return juce::String::fromUTF8("Equalização");
        case EffectKind::reverb: return juce::String::fromUTF8("Ambiente");
        case EffectKind::cabinet:
        case EffectKind::drive:
        case EffectKind::amp:
        case EffectKind::gate: return juce::String::fromUTF8("Guitarra");
    }
    return {};
}
}  // namespace

daw::Status addEffectWithDefaults(Backend& backend, Id track, EffectKind kind)
{
    const auto added = backend.effects().add(track, kind);
    if (!added.ok()) {
        return daw::Status{added.error()};
    }
    if (const auto* spec = fx::specOf(kind)) {
        for (const auto& control : spec->controls) {
            backend.effects().setParam(added.value(), control.key, fx::toEngine(control.map, control.def), true);
        }
        if (spec->bandButtons) {
            applyBandSettings(backend, added.value(), false, true);
        }
    }
    return std::monostate{};
}

AddMenu::AddMenu(bool instruments)
{
    if (instruments) {
        const auto category = juce::String{"Instrumento"};
        rows_.push_back(Row{EffectKind::eq, "Drum rack", category, InstrumentKind::drumRack});
        rows_.push_back(Row{EffectKind::eq, "Sampler SFZ", category, InstrumentKind::sfz});
    }
    // só os nativos com tela (fxSpecs), em ordem alfabética, como no desenho
    for (const auto& spec : fx::fxSpecs()) {
        rows_.push_back(Row{spec.kind, juce::String::fromUTF8(spec.title), categoryOf(spec.kind)});
    }
    std::sort(rows_.begin(), rows_.end(), [](const Row& a, const Row& b) { return a.title < b.title; });
    setInterceptsMouseClicks(true, true);
    setWantsKeyboardFocus(true);
}

void AddMenu::showOver(juce::Component& parent, juce::Point<int> anchor)
{
    anchor_ = anchor;
    setBounds(parent.getLocalBounds());
    parent.addAndMakeVisible(this);
    toFront(true);
    grabKeyboardFocus();
}

juce::Rectangle<int> AddMenu::panelBounds() const
{
    const int height = kPad * 2 + kHeaderH + kRowH * static_cast<int>(rows_.size());
    const int x = std::clamp(anchor_.x, 4, std::max(4, getWidth() - kWidth - 4));
    const int y = std::clamp(anchor_.y, 4, std::max(4, getHeight() - height - 4));
    return {x, y, kWidth, height};
}

juce::Rectangle<int> AddMenu::rowBounds(int index) const
{
    const auto panel = panelBounds();
    return {panel.getX() + kPad, panel.getY() + kPad + kHeaderH + index * kRowH, panel.getWidth() - kPad * 2, kRowH};
}

int AddMenu::rowAt(juce::Point<int> point) const
{
    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        if (rowBounds(i).contains(point)) {
            return i;
        }
    }
    return -1;
}

void AddMenu::paint(juce::Graphics& g)
{
    // a camada cobre a janela e não pinta nada fora do painel (o fundo é transparente)
    const auto panel = panelBounds();
    g.setColour(token("superficie-2"));
    g.fillRect(panel);
    g.setColour(token("controle-ativo"));
    g.drawRect(panel.toFloat(), 1.0f);

    const auto header = juce::Rectangle<float>(static_cast<float>(panel.getX() + kPad), static_cast<float>(panel.getY() + kPad),
                                               static_cast<float>(kWidth - kPad * 2), static_cast<float>(kHeaderH));
    draw::drawText(g, juce::String::fromUTF8("Efeitos do PlayRec"), header.withTrimmedLeft(8.0f), fonts::text(12.0f, 600),
                   token("texto-apoio"), juce::Justification::centredLeft);

    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        const auto row = rowBounds(i);
        if (i == hover_) {
            g.setColour(token("controle-ativo"));
            g.fillRect(row);
        }
        const auto area = row.toFloat();
        draw::drawText(g, rows_[static_cast<std::size_t>(i)].title, area.withTrimmedLeft(8.0f).withTrimmedRight(96.0f),
                       fonts::text(13.0f, 600), token("texto"), juce::Justification::centredLeft);
        draw::drawText(g, rows_[static_cast<std::size_t>(i)].category, area.withTrimmedRight(8.0f), fonts::text(12.0f, 500),
                       token("texto-apoio"), juce::Justification::centredRight);
    }
}

void AddMenu::mouseMove(const juce::MouseEvent& event)
{
    const int hover = rowAt(event.getPosition());
    if (hover != hover_) {
        hover_ = hover;
        repaint();
    }
}

void AddMenu::mouseExit(const juce::MouseEvent&)
{
    if (hover_ != -1) {
        hover_ = -1;
        repaint();
    }
}

void AddMenu::mouseDown(const juce::MouseEvent& event)
{
    if (!panelBounds().contains(event.getPosition()) && onDismiss) {
        onDismiss();
    }
}

void AddMenu::mouseUp(const juce::MouseEvent& event)
{
    const int index = rowAt(event.getPosition());
    if (index < 0) {
        return;
    }
    const auto& row = rows_[static_cast<std::size_t>(index)];
    if (row.instrument && onPickInstrument) {
        onPickInstrument(*row.instrument);
    } else if (!row.instrument && onPick) {
        onPick(row.kind);
    }
}

bool AddMenu::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && onDismiss) {
        onDismiss();
        return true;
    }
    return false;
}
}  // namespace daw::ui
