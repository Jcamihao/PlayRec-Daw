#pragma once

#include "core/Id.h"
#include "core/ports/ITimbres.h"
#include "core/Timbre.h"
#include "ui/shell/timbres/TimbreList.h"
#include "ui/widgets/KeyButton.h"
#include "ui/widgets/MenuList.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace daw::ui {
// Categoria Timbres do navegador (peça Navegador, modo timbres). Desenha o próprio cabeçalho (Nome, contagem),
// os botões, a lista com grupos, a estrela, o aviso de plugin ausente e a caixa de baixo com a cadeia do selecionado.
// A lista é lida do motor em refresh() e em setTrack(), nunca no paint. Teclado: setas, Enter aplica, F2 renomeia,
// Del apaga. Clique duplo aplica. Salvar, aplicar e apagar saem por callbacks (quem decide é TimbreActions).
class TimbresPanel : public juce::Component {
public:
    explicit TimbresPanel(ITimbres& timbres);
    ~TimbresPanel() override;

    void refresh();                     // relê a lista do motor: ao abrir e depois de cada ação (não a cada quadro)
    void setTrack(std::optional<Id> track, const juce::String& name);  // faixa de "Aplicar em …"; relê só se mudou
    void setSearch(const juce::String& text);
    void setFavoritesOnly(bool on);     // botão Favoritos
    void selectNamed(const juce::String& name);  // seleciona um timbre pelo nome (só para o snapshot)
    void openMenuNamed(const juce::String& name);  // abre o menu "..." do timbre pelo nome (snapshot)
    void renameNamed(const juce::String& name);    // põe o timbre pelo nome em renomeação (snapshot)

    void paint(juce::Graphics& g) override;
    void resized() override;
    void visibilityChanged() override;
    bool keyPressed(const juce::KeyPress& key) override;

    std::function<void(const daw::Status&)> onStatus;  // erro de chamada: mostrado como nos outros painéis
    std::function<void()> onClearSearch;               // "Limpar" do estado vazio: quem guarda a busca a apaga
    std::function<void()> onSave;                      // "+ Salvar" e "Salvar a cadeia da faixa" do estado vazio
    std::function<void(const std::string&)> onApply;   // "Aplicar em <faixa>", Enter, duplo clique, menu
    std::function<void(const std::string&)> onDelete;  // Del e menu
    std::function<void()> onChanged;                   // renomeou, favoritou ou apagou: quem mostra os timbres relê
    // Arrastar uma linha (começa depois de 4 px). Posições de tela. onDragEnd(false) = Esc.
    std::function<void(const std::string& id, const juce::String& name, juce::Point<int>)> onDrag;
    std::function<void(const std::string& id, juce::Point<int>)> onDrop;
    std::function<void()> onDragCancel;

    void mouseDown(const juce::MouseEvent& e) override;  // ouvinte global: clique fora fecha o menu

private:
    class Body;
    enum class Kind { group, row, star, action };
    struct Hit {
        Kind kind;
        juce::Rectangle<int> bounds;  // coordenadas da lista (dentro da área com rolagem)
        int group;                    // índice em groups_ (-1 no estado vazio)
        int item;                     // índice em groups_[group].shown (só linhas e estrelas)
    };

    void rebuild();                     // recalcula grupos, estado vazio e cadeia; depois resized()
    void refreshUse();                  // timbre que a faixa usa agora e se mudou (onTrack)
    void layoutList();                  // posições da lista (hits_) e altura da área com rolagem
    void paintList(juce::Graphics& g);
    void paintChain(juce::Graphics& g) const;
    void paintHeader(juce::Graphics& g) const;
    void clickList(juce::Point<int> at, bool twice, bool popup);
    void runEmptyAction();
    void setFavourite(const std::string& id, bool favourite);
    void moveSelection(int step);
    void openMenu(const std::string& id, juce::Point<int> anchor);  // anchor em coordenadas do painel
    void closeMenu();
    void beginRename(const std::string& id);
    void endRename(bool commit);
    bool applicable() const;            // há faixa e o timbre selecionado não é o que ela já usa sem mudança
    int bodyWidth() const;
    void dragList(const juce::MouseEvent& e);
    void releaseList(const juce::MouseEvent& e);
    void cancelDrag();
    void refreshBlocked();              // motivo de não poder aplicar o selecionado na faixa (preview)

    ITimbres& timbres_;
    std::vector<TimbreInfo> all_;
    timbres::ListState state_;
    std::vector<std::string> collapsed_;
    std::string selected_;
    std::vector<timbres::Group> groups_;
    std::vector<Hit> hits_;
    timbres::Empty empty_ = timbres::Empty::none;
    juce::String emptyTitle_, emptyText_, emptyAction_;
    std::optional<Id> track_;
    juce::String trackName_;
    std::string trackTimbre_;   // id do timbre que a faixa usa ("" = nenhum)
    bool trackModified_ = false;
    int listHeight_ = 0;
    int chainHeight_ = 0;
    int shownCount_ = 0;
    std::optional<TimbreInfo> chain_;  // o selecionado, se aparece na lista
    std::string renaming_;             // id do timbre em renomeação ("" = nenhum)
    std::unique_ptr<juce::TextEditor> rename_;
    std::unique_ptr<MenuList> menu_;
    std::vector<std::unique_ptr<MenuList>> retired_;  // menus fechados: somem só na próxima abertura (não destruir dentro do próprio clique)
    std::string menuFor_;
    std::string pressed_;   // linha onde o botão desceu ("" = nenhuma ou arrasto cancelado)
    bool dragging_ = false;
    std::string blocked_;   // vazio = pode aplicar

    KeyButton favourites_{"Favoritos"};
    KeyButton save_{"+ Salvar"};
    KeyButton apply_{"Aplicar"};
    KeyButton menuButton_{"..."};
    juce::Viewport viewport_;
    std::unique_ptr<Body> body_;
};
}  // namespace daw::ui
