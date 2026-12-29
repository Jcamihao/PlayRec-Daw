#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace daw::ui {
struct MenuRow {
    int id = 0;
    juce::String label;
    juce::String detail;  // atalho ou valor, à direita
    bool enabled = true;
    bool primary = false;  // destacado (classe tecla)
    bool divider = false;  // linha separadora (ignora os outros campos)
};

// Lista de menu flutuante (classe do menu do projeto).
class MenuList : public juce::Component {
public:
    static constexpr int kWidth = 260;

    void setRows(std::vector<MenuRow> rows);
    int preferredHeight() const;
    std::function<void(int)> onPick;

    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent&) override { hovered_ = -1; repaint(); }
    void mouseUp(const juce::MouseEvent& e) override;

private:
    juce::Rectangle<int> rowBounds(int index) const;
    int rowAt(juce::Point<int> position) const;

    std::vector<MenuRow> rows_;
    int hovered_ = -1;
};
}  // namespace daw::ui
