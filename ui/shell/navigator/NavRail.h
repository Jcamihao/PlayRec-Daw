#pragma once

#include "ui/shell/navigator/NavData.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace daw::ui::nav {
// Coluna da esquerda: Coleções, Categorias e Lugares. Larga (128 px) tem os nomes; estreita (44 px), só os ícones.
class Rail : public juce::Component, public juce::SettableTooltipClient {
public:
    struct State {
        int category = samples;
        int colour = 0;
        int place = 0;
        bool collapsed = false;  // navegador recolhido: a categoria atual não fica acesa
        bool labelled = true;
        juce::StringArray places;
    };

    Rail();
    void setState(State state);

    std::function<void(int)> onCategory;
    std::function<void(int)> onCollection;  // 0 = favoritos; N = paleta-N
    std::function<void(int)> onPlace;
    std::function<void(int)> onRemovePlace;
    std::function<void()> onAddPlace;

    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    enum class Kind { title, collection, category, place, addPlace, gap };
    struct Item {
        Kind kind;
        int value;
        juce::String name;
        int y;
        int height;
    };
    void build();
    int itemAt(juce::Point<int> at) const;

    State state_;
    std::vector<Item> items_;
    int hover_ = -1;
    int scroll_ = 0;
    int contentHeight_ = 0;
};
}  // namespace daw::ui::nav
