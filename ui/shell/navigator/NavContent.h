#pragma once

#include "ui/shell/navigator/NavData.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace daw::ui::nav {
// Painel da categoria: cabeçalho da coluna (com tags ou grupos), a árvore e o cartão do item escolhido.
class Content : public juce::Component, public juce::SettableTooltipClient {
public:
    struct Model {
        juce::String column;
        juce::String count;
        std::vector<Row> rows;
        bool narrow = false;
        bool tags = false;    // chips de samples
        bool groups = false;  // Tipo / Fabricante, escanear
        bool byMaker = false;
        std::set<std::string> activeTags;
        std::string query;
        juce::String target;  // faixa que recebe o plugin ou efeito; vazio = nenhuma
    };

    void setModel(Model model);
    void select(int index);
    int selected() const { return selected_; }
    const Row* selectedRow() const;
    const std::vector<Row>& rows() const { return model_.rows; }

    std::function<void(int)> onPick;    // clique numa linha (pasta e grupo: abrir ou fechar)
    std::function<void(int)> onDouble;
    std::function<void(int, juce::Point<int>)> onMenu;
    std::function<void(int, juce::Point<int> screen, bool released)> onDrag;
    std::function<void(int)> onCard;    // botão do cartão
    std::function<void(const std::string&)> onTag;
    std::function<void()> onClear;      // busca e tags
    std::function<void(bool)> onGroupBy;
    std::function<void()> onScan;
    std::function<void()> onAddPlace;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    struct Hit {
        juce::Rectangle<int> area;
        std::function<void()> click;
    };
    int headerHeight() const;
    int cardHeight() const;  // 0 sem cartão
    juce::Rectangle<int> listArea() const;
    int rowAt(juce::Point<int> at) const;
    void paintHeader(juce::Graphics& g);
    void paintRows(juce::Graphics& g);
    void paintCard(juce::Graphics& g);
    void paintEmpty(juce::Graphics& g);
    void button(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& label, bool primary,
                std::function<void()> click, float px = 13.0f);

    Model model_;
    std::vector<Hit> hits_;
    int selected_ = -1;
    int scroll_ = 0;
    bool dragging_ = false;
};
}  // namespace daw::ui::nav
