#pragma once

#include "engine/Updater.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace daw::ui {
class UpdateDialog;

// Atualização do app: procura em segundo plano, avisa, baixa e abre o instalador com um clique.
// Nunca interrompe quem está tocando ou gravando e nunca fecha sem passar pelo "salvar?".
class Updates : private juce::Timer {
public:
    // O que a tela empresta: tudo chamado na thread da janela.
    struct Host {
        std::function<bool()> busy;       // tocando ou gravando
        std::function<bool()> modalOpen;  // outro diálogo na tela
        std::function<void(std::unique_ptr<juce::Component>)> show;
        std::function<void()> close;
        std::function<void(std::function<void()>)> runIfSaved;
        std::function<void()> quit;
        std::function<void(const juce::String& title, const juce::String& detail, bool alert)> notice;
    };

    explicit Updates(Host host);
    ~Updates() override;

    // manual: pedido no menu, responde também "sem novidade" e os erros. Ao abrir o app, silêncio.
    void check(bool manual);

private:
    class Worker;

    void timerCallback() override;
    void offer();
    void download();
    void install(const juce::File& setup);

    Host host_;
    Updater updater_;
    std::optional<update::Manifest> found_;
    juce::Component::SafePointer<UpdateDialog> dialog_;
    std::unique_ptr<Worker> worker_;

    JUCE_DECLARE_WEAK_REFERENCEABLE(Updates)
};
}  // namespace daw::ui
