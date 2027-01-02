#pragma once

#include "engine/Updater.h"
#include "ui/options/OptionsModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace daw::ui {
// Atualização do app: procura e baixa em segundo plano e abre o instalador quando o usuário manda.
// O estado aparece em Opções > Sobre. Nunca interrompe quem toca ou grava nem fecha sem o "salvar?".
class Updates {
public:
    // O que a tela empresta: tudo chamado na thread da janela.
    struct Host {
        std::function<bool()> busy;  // tocando ou gravando
        std::function<void()> changed;
        std::function<void()> found;  // há versão nova (a verificação automática avisa)
        std::function<bool()> unsaved;  // há mudanças por salvar
        std::function<void(std::function<void()>)> save;  // chama a continuação só se salvar
        std::function<std::string()> projectPath;         // para reabrir depois de instalar; "" sem arquivo
        std::function<void()> quit;
        std::function<void(const juce::String& title, const juce::String& detail, bool alert)> notice;
    };

    explicit Updates(Host host);
    ~Updates();

    // manual: pedido pelo usuário, mostra os erros. Ao abrir o app, silêncio.
    void check(bool manual);
    const options::UpdateFact& fact() const { return fact_; }
    void press(const std::string& button);  // o texto do botão do cartão ou da janela
    bool asking() const { return asking_; }  // "salvar antes de instalar?" na janela
    void preview(options::UpdateFact fact);  // só o snapshot

private:
    class Worker;

    void download();
    void install();
    void set(options::UpdateState state);

    Host host_;
    Updater updater_;
    bool asking_ = false;
    std::optional<update::Manifest> found_;
    juce::File setup_;
    options::UpdateFact fact_;
    std::unique_ptr<Worker> worker_;

    JUCE_DECLARE_WEAK_REFERENCEABLE(Updates)
};
}  // namespace daw::ui
