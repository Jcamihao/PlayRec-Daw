#pragma once

#include "ui/widgets/KeyButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace daw::ui {
// Painel esquerdo (peça Navegador do mockup): aberto ou recolhido para o trilho de 44 px. A largura
// aberta vai de 240 a 460 px (padrão 320) e a borda direita arrasta; duplo clique volta ao padrão.
// Ainda sem conteúdo: listas no estado vazio e ações desabilitadas.
class Navigator : public juce::Component {
public:
    static constexpr int kWidth = 320;      // padrão
    static constexpr int kMinWidth = 240;
    static constexpr int kMaxWidth = 460;
    static constexpr int kRailWidth = 44;

    Navigator();
    ~Navigator() override;

    void setLayout(bool open, bool narrow);  // narrow: sem rótulos das categorias (janela < 1600 px)
    void setWidth(int width);                // aberto: limitado a 240..460 px
    int width() const { return width_; }
    int preferredWidth() const;

    std::function<void()> onToggle;
    std::function<void(int)> onResize;     // arrasto da borda: largura pedida (ainda não gravada)
    std::function<void()> onResizeEnd;     // soltou a borda: gravar
    std::function<void()> onResetWidth;    // duplo clique na borda

    void paint(juce::Graphics& g) override;
    void resized() override;
    void focusSearch();  // Ctrl+F: abre o navegador e põe o cursor na busca

private:
    class Category;
    class Edge;

    void select(int index);
    int railWidth() const;
    void beginEdgeDrag(int screenX);
    void dragEdge(int screenX);
    void endEdgeDrag();

    bool open_ = true;
    bool narrow_ = false;
    int width_ = kWidth;
    int selected_ = 0;
    int dragFromX_ = 0;
    int dragStartWidth_ = kWidth;
    std::vector<std::unique_ptr<Category>> categories_;
    KeyButton toggle_, addFolder_, scan_;
    std::unique_ptr<Edge> edge_;
    std::unique_ptr<juce::TextEditor> search_;  // campo "Buscar", transparente sobre o desenho do campo
};
}  // namespace daw::ui
