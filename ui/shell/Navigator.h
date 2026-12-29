#pragma once

#include "ui/widgets/KeyButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace daw::ui {
// Painel esquerdo (peça Navegador do mockup): aberto (320 px, 240 em janela estreita) ou recolhido
// para o trilho de 44 px. Ainda sem conteúdo: listas no estado vazio e ações desabilitadas.
class Navigator : public juce::Component {
public:
    static constexpr int kWidth = 320;
    static constexpr int kNarrowWidth = 240;
    static constexpr int kRailWidth = 44;

    Navigator();
    ~Navigator() override;

    void setLayout(bool open, bool narrow);
    int preferredWidth() const;

    std::function<void()> onToggle;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    class Category;

    void select(int index);
    int railWidth() const;

    bool open_ = true;
    bool narrow_ = false;
    int selected_ = 0;
    std::vector<std::unique_ptr<Category>> categories_;
    KeyButton toggle_, addFolder_, scan_;
};
}  // namespace daw::ui
