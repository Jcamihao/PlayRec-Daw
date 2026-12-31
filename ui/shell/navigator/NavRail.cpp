#include "ui/shell/navigator/NavRail.h"

#include <algorithm>
#include <array>

namespace daw::ui::nav {
namespace {
constexpr int kPad = 6;
constexpr int kRow = 27;
constexpr int kTitle = 24;
constexpr int kGap = 9;

struct Spec {
    const char* name;
    Glyph icon;
};

const std::array<Spec, 8> kCategories{{{"Todos", glyph::all}, {"Plugins VST", glyph::plug},
    {"Instrumentos", glyph::instrument}, {"Efeitos", glyph::effect}, {"Timbres", glyph::timbre}, {"Samples", glyph::sample},
    {"Clipes", glyph::clip}, {"Projetos", glyph::project}}};

const std::array<std::pair<const char*, int>, 5> kCollections{
    {{"Favoritos", 0}, {"Peso", 20}, {"Clima", 14}, {"Vozes", 16}, {"Novo", -1}}};
}  // namespace

Rail::Rail()
{
    build();
}

void Rail::setState(State state)
{
    state_ = std::move(state);
    build();
    repaint();
}

void Rail::build()
{
    items_.clear();
    int y = kPad;
    const auto add = [&](Kind kind, int value, const juce::String& name, int height) {
        items_.push_back({kind, value, name, y, height});
        y += height;
    };
    const auto title = [&](const char* name) {
        if (state_.labelled) {
            add(Kind::title, 0, juce::String::fromUTF8(name), kTitle);
        }
    };
    title("Coleções");
    for (const auto& [name, colour] : kCollections) {
        add(Kind::collection, colour, juce::String::fromUTF8(name), kRow);
    }
    add(Kind::gap, 0, {}, kGap);
    title("Categorias");
    for (int i = 0; i < static_cast<int>(kCategories.size()); ++i) {
        add(Kind::category, i, juce::String::fromUTF8(kCategories[static_cast<std::size_t>(i)].name), kRow);
    }
    add(Kind::gap, 0, {}, kGap);
    title("Lugares");
    for (int i = 0; i < state_.places.size(); ++i) {
        add(Kind::place, i, state_.places[i], kRow);
    }
    add(Kind::addPlace, 0, "Pasta", kRow);
    contentHeight_ = y + kPad;
}

int Rail::itemAt(juce::Point<int> at) const
{
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        const auto& item = items_[static_cast<std::size_t>(i)];
        if (item.kind != Kind::title && item.kind != Kind::gap && at.y + scroll_ >= item.y && at.y + scroll_ < item.y + item.height) {
            return i;
        }
    }
    return -1;
}

void Rail::paint(juce::Graphics& g)
{
    g.fillAll(token("superficie"));
    g.setColour(token("borda"));
    g.fillRect(getWidth() - 1, 0, 1, getHeight());
    scroll_ = std::clamp(scroll_, 0, std::max(0, contentHeight_ - getHeight()));
    const int pad = state_.labelled ? 7 : 10;
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        const auto& item = items_[static_cast<std::size_t>(i)];
        const juce::Rectangle<int> row{4, item.y - scroll_, getWidth() - 9, item.height};
        if (item.kind == Kind::gap) {
            continue;
        }
        if (item.kind == Kind::title) {
            text(g, item.name, row.withTrimmedLeft(7), 11.0f, 600, token("texto-apoio"));
            continue;
        }
        const bool on = item.kind == Kind::category ? state_.category == item.value
                        : item.kind == Kind::collection ? state_.category == collection && state_.colour == item.value
                                                        : item.kind == Kind::place && state_.category == place && state_.place == item.value;
        const bool lit = on && !state_.collapsed;
        if (lit) {
            box(g, row.toFloat(), "ligado", 1.0f);
        } else if (i == hover_) {
            box(g, row.toFloat(), "controle-hover", 1.0f);
        }
        if (on) {
            g.setColour(token("lampada"));
            g.fillRect(row.withWidth(3));
        }
        auto ink = token("texto");
        if (item.kind == Kind::category) {
            ink = token(on ? (lit ? "ligado-texto" : "texto") : "texto-apoio");
        } else if (lit) {
            ink = token("ligado-texto");
        } else if (item.kind == Kind::addPlace || (item.kind == Kind::collection && item.value < 0)) {
            ink = token("texto-apoio");
        }
        const auto icon = juce::Rectangle<float>{static_cast<float>(row.getX() + pad), static_cast<float>(row.getY()) + 5.5f,
                                                 16.0f, 16.0f};
        if (item.kind == Kind::category) {
            draw(g, kCategories[static_cast<std::size_t>(item.value)].icon, icon, ink);
        } else if (item.kind == Kind::place) {
            draw(g, glyph::folder, icon, ink, 1.8f);
        } else if (item.kind == Kind::addPlace || item.value < 0) {
            text(g, "+", icon.toNearestInt().expanded(2), 15.0f, 400, ink, juce::Justification::centred);
        } else if (item.value == 0) {
            draw(g, glyph::star16, icon.reduced(1.5f), ink, 1.0f, 16.0f);
        } else {
            g.setColour(token("paleta-" + juce::String{item.value}));
            g.fillRect(icon.reduced(2.5f));
        }
        if (state_.labelled) {
            text(g, item.name, row.withTrimmedLeft(pad + 25).withTrimmedRight(2), 12.0f, 500, ink);
        }
    }
}

void Rail::mouseMove(const juce::MouseEvent& e)
{
    const int index = itemAt(e.getPosition());
    if (index == hover_) {
        return;
    }
    hover_ = index;
    juce::String tip;
    if (index >= 0) {
        const auto& item = items_[static_cast<std::size_t>(index)];
        if (item.kind == Kind::place) {
            tip = item.name + juce::String::fromUTF8(". Botão direito tira do navegador");
        } else if (!state_.labelled) {
            tip = item.name;
        }
    }
    setTooltip(tip);
    repaint();
}

void Rail::mouseExit(const juce::MouseEvent&)
{
    hover_ = -1;
    repaint();
}

void Rail::mouseUp(const juce::MouseEvent& e)
{
    const int index = itemAt(e.getPosition());
    if (index < 0) {
        return;
    }
    const auto item = items_[static_cast<std::size_t>(index)];
    if (e.mods.isPopupMenu()) {
        if (item.kind == Kind::place && onRemovePlace) {
            onRemovePlace(item.value);
        }
        return;
    }
    if (item.kind == Kind::category && onCategory) {
        onCategory(item.value);
    } else if (item.kind == Kind::collection && item.value >= 0 && onCollection) {
        onCollection(item.value);
    } else if (item.kind == Kind::place && onPlace) {
        onPlace(item.value);
    } else if (item.kind == Kind::addPlace && onAddPlace) {
        onAddPlace();
    }
}

void Rail::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    scroll_ -= juce::roundToInt(wheel.deltaY * 120.0f);
    repaint();
}
}  // namespace daw::ui::nav
