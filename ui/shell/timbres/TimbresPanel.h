#pragma once

#include "core/ports/ITimbres.h"
#include "core/Timbre.h"
#include "ui/shell/timbres/TimbreList.h"
#include "ui/widgets/KeyButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace daw::ui {
// Categoria Timbres do navegador (peça Navegador, modo timbres). Aqui: lista com grupos, busca (a faixa de busca é
// do navegador), favoritos, estrela, aviso de plugin ausente, cadeia do timbre selecionado e estados vazios.
// Salvar, aplicar e o menu do timbre entram nas fatias seguintes; o botão Aplicar só aparece desenhado.
class TimbresPanel : public juce::Component {
public:
    explicit TimbresPanel(ITimbres& timbres);
    ~TimbresPanel() override;

    void refresh();                     // relê a lista do motor: ao abrir e depois de cada ação (não a cada quadro)
    void setSearch(const juce::String& text);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void visibilityChanged() override;

    std::function<void(const daw::Status&)> onStatus;  // erro de chamada: mostrado como nos outros painéis
    std::function<void()> onClearSearch;               // "Limpar" do estado vazio: quem guarda a busca a apaga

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
    void layoutList();                  // posições da lista (hits_) e altura da área com rolagem
    void paintList(juce::Graphics& g);
    void paintChain(juce::Graphics& g) const;
    void clickList(juce::Point<int> at);
    void runEmptyAction();
    void setFavourite(const std::string& id, bool favourite);
    int bodyWidth() const;

    ITimbres& timbres_;
    std::vector<TimbreInfo> all_;
    timbres::ListState state_;
    std::vector<std::string> collapsed_;
    std::string selected_;
    std::vector<timbres::Group> groups_;
    std::vector<Hit> hits_;
    timbres::Empty empty_ = timbres::Empty::none;
    juce::String emptyTitle_, emptyText_, emptyAction_;
    int listHeight_ = 0;
    int chainHeight_ = 0;
    std::optional<TimbreInfo> chain_;  // o selecionado, se aparece na lista

    KeyButton favourites_{"Só favoritos"};
    KeyButton save_{"Salvar"};
    KeyButton apply_{"Aplicar"};
    juce::Viewport viewport_;
    std::unique_ptr<Body> body_;
};
}  // namespace daw::ui
