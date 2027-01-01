#pragma once

#include "core/InstrumentChoice.h"
#include "ui/shell/navigator/NavContent.h"
#include "ui/shell/navigator/NavData.h"
#include "ui/shell/navigator/NavFooter.h"
#include "ui/shell/navigator/NavRail.h"
#include "ui/widgets/KeyButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>

namespace daw::ui {
// Painel esquerdo (peça Navegador do mockup): busca e recolher no topo, a coluna Coleções/Categorias/Lugares,
// o painel da categoria e a pré-escuta. De 240 a 460 px (padrão 320); abaixo de 280 a coluna fica só com ícones.
// Recolhido vira o trilho de 44 px.
class Navigator : public juce::Component {
public:
    static constexpr int kWidth = 320;      // padrão
    static constexpr int kMinWidth = 240;
    static constexpr int kMaxWidth = 460;
    static constexpr int kRailWidth = 44;

    Navigator();
    ~Navigator() override;

    void connect(Backend& backend);  // de onde vêm plugins, clipes, projeto e a pré-escuta
    const nav::Data& data() const { return data_; }  // pastas do usuário, para o scan de plugins
    void reload();                   // o projeto ou os plugins mudaram
    void syncTarget();               // a faixa escolhida mudou: o cartão diz o nome dela

    void setLayout(bool open);
    void setWidth(int width);  // aberto: limitado a 240..460 px
    static constexpr int kTimbresCategory = nav::timbres;
    // Conteúdo próprio de uma categoria. A faixa de busca continua do navegador.
    void setCategoryPanel(int category, juce::Component& panel);
    void showCategory(int index);          // abre a categoria (como o clique nela)
    void showPlace(int index);
    void showInstruments(int selectedItem = -1);
    void selectNamed(const juce::String& name);  // linha da lista (snapshot)
    void openMenuNamed(const juce::String& name);  // menu de botão direito (snapshot)
    void showResizeHandle();                      // alça puxada com a largura (snapshot)
    void setSearchText(const juce::String& text);  // preenche ou limpa sem avisar onSearch
    std::function<void(const juce::String&)> onSearch;  // cada mudança na busca
    int width() const { return width_; }
    int preferredWidth() const;

    std::function<void()> onToggle;
    std::function<void(int)> onResize;     // arrasto da borda: largura pedida (ainda não gravada)
    std::function<void()> onResizeEnd;     // soltou a borda: gravar
    std::function<void()> onResetWidth;    // duplo clique na borda

    std::function<void(const InstrumentChoice&)> onPlaceInstrument;  // duplo clique
    std::function<void(const InstrumentChoice&)> onCreateTrack;      // "Criar faixa com ele"
    std::function<void(const InstrumentChoice&, juce::Point<int> screen, bool released)> onDragInstrument;
    // Faixa escolhida (nome); vazio = nenhuma. onInsert põe o efeito ou o plugin da linha nela.
    // Efeito ou plugin de efeito arrastado da lista.
    std::function<void(const nav::Row&, juce::Point<int> screen, bool released)> onDragEffect;
    std::function<juce::String()> targetName;
    std::function<void(const nav::Row&)> onInsert;
    std::function<void(const juce::File&)> onOpenProject;
    std::function<void()> onScanPlugins;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;
    void focusSearch();  // Ctrl+F: abre o navegador e põe o cursor na busca

private:
    class Edge;
    class Menu;

    void select(int category);
    void rebuild();  // coluna, linhas e rodapé a partir do estado
    bool showingPanel() const;
    bool narrow() const { return width_ < 280; }
    int railWidth() const;
    void pick(int index);
    void activate(int index);
    void card(int index);
    void openMenu(int index, juce::Point<int> at);
    void closeMenu();
    void chooseFolder();
    void beginEdgeDrag(int screenX);
    void dragEdge(int screenX);
    void endEdgeDrag();

    bool open_ = true;
    int width_ = kWidth;
    nav::View view_;
    juce::String target_;
    nav::Data data_;
    int dragFromX_ = 0;
    int dragStartWidth_ = kWidth;
    bool dragging_ = false;  // borda puxada
    nav::Rail rail_;
    nav::Content content_;
    nav::Footer footer_;
    KeyButton toggle_;
    juce::TextEditor search_;
    juce::Component* panel_ = nullptr;
    int panelCategory_ = -1;
    std::unique_ptr<Edge> edge_;
    std::unique_ptr<Menu> menu_;
    std::unique_ptr<juce::FileChooser> chooser_;
};
}  // namespace daw::ui
