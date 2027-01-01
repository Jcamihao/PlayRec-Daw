#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace daw::ui {
// Uma linha dos menus da barra (mockup Main, lista MI).
struct AppMenuRow {
    juce::String label;
    juce::String detail;           // atalho ou valor, à direita
    std::function<void()> action;  // vazio: desabilitada (fora de contexto)
    bool checked = false;
    bool gapBefore = false;        // separador do design: 8 px de respiro, sem linha
    bool highlighted = false;      // só o snapshot (mockup: "Salvar" aceso)
};

// Lista suspensa da barra de menus: 264 px, linhas de 28 px.
class AppMenu : public juce::Component {
public:
    static constexpr int kWidth = 264;

    void setRows(std::vector<AppMenuRow> rows);
    std::function<void(std::function<void()>)> onPick;

    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent&) override { hovered_ = -1; repaint(); }
    void mouseUp(const juce::MouseEvent& e) override;

private:
    juce::Rectangle<int> rowBounds(int index) const;
    int rowAt(juce::Point<int> position) const;

    std::vector<AppMenuRow> rows_;
    int hovered_ = -1;
};
}  // namespace daw::ui
