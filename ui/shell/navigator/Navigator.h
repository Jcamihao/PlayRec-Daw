#pragma once

#include "core/InstrumentChoice.h"
#include "ui/widgets/KeyButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace daw::ui {
// Painel esquerdo (peça Navegador do mockup): aberto ou recolhido para o trilho de 44 px. A largura
// aberta vai de 240 a 460 px (padrão 320) e a borda direita arrasta; duplo clique volta ao padrão.
// A categoria Instrumentos lista os instrumentos; as outras seguem no estado vazio.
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
    static constexpr int kTimbresCategory = 4;  // "Timbres", depois de "Efeitos"
    // Conteúdo próprio de uma categoria, abaixo do título. A faixa de busca e o rodapé continuam do navegador.
    void setCategoryPanel(int category, juce::Component& panel);
    void showCategory(int index);          // abre a categoria (como o clique nela; só para o snapshot)
    void setSearchText(const juce::String& text);  // preenche ou limpa sem avisar onSearch
    std::function<void(const juce::String&)> onSearch;  // cada mudança na busca
    int width() const { return width_; }
    int preferredWidth() const;

    std::function<void()> onToggle;
    std::function<void(int)> onResize;     // arrasto da borda: largura pedida (ainda não gravada)
    std::function<void()> onResizeEnd;     // soltou a borda: gravar
    std::function<void()> onResetWidth;    // duplo clique na borda

    // instrumentos (mockup InsArrasta): lidos de novo a cada vez que a categoria é aberta
    std::function<std::vector<PluginDesc>()> plugins;
    std::function<void(const InstrumentChoice&)> onPlaceInstrument;  // duplo clique ou "Criar faixa com ele"
    std::function<void(const InstrumentChoice&)> onCreateTrack;
    std::function<void(const InstrumentChoice&, juce::Point<int> screen, bool released)> onDragInstrument;
    void showInstruments(int selectedItem = -1);  // abre a categoria (o snapshot também usa)

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void focusSearch();  // Ctrl+F: abre o navegador e põe o cursor na busca

private:
    class Category;
    class Edge;

    void select(int index);
    bool listing() const;  // categoria Instrumentos, com o painel aberto
    void loadItems();
    juce::Rectangle<int> listArea() const;
    juce::Rectangle<int> createArea() const;  // "Criar faixa com ele"
    int itemAt(juce::Point<int> at) const;
    void paintInstruments(juce::Graphics& g);
    std::vector<InstrumentChoice> items_;
    int item_ = -1;  // escolhido na lista
    int scroll_ = 0;
    bool dragging_ = false;
    bool showingPanel() const;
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
    juce::TextEditor search_;
    juce::Component* panel_ = nullptr;
    int panelCategory_ = -1;
    std::unique_ptr<Edge> edge_;
};
}  // namespace daw::ui
