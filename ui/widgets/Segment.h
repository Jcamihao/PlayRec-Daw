#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace daw::ui {
// Grupo em pílula (classe campo): fundo preto, itens com 3 px de margem e 2 px de espaço.
class Segment : public juce::Component {
public:
    struct Item {
        juce::Component* component;
        int width;
    };

    void setItems(std::vector<Item> items);
    int preferredWidth() const;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    std::vector<Item> items_;
};
}  // namespace daw::ui
