#pragma once

#include "core/Id.h"
#include "core/ports/IStems.h"
#include "ui/widgets/KeyButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <set>
#include <string>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// Janelas "Separar Stems" (620) e "Detalhar" (460), iguais ao design (Separar.dc.html e FolhaStems).
// Só mostram: o trabalho roda no motor, e fechar a janela não o interrompe.
class StemsWindow : public juce::Component, private juce::Timer {
public:
    enum class Kind { stems, drums, voice };

    struct Target {
        Kind kind = Kind::stems;
        Id clip = 0;
        StemSource source;
        juce::Colour wave;           // cor da faixa
        std::string colourHex;       // cor da faixa original, para o grupo
        juce::String group;          // Detalhar: grupo onde a faixa está
    };

    // Estados do snapshot (mockups St* e Dt*).
    enum class Preview { twelveOff, four, noModel, recording, running, paused, done, memory, disk, audio };

    // backend nulo: só o desenho (snapshot).
    StemsWindow(Backend* backend, Target target);
    ~StemsWindow() override;

    std::function<void()> onClose;
    std::function<void()> onFolders;  // "Trocar pasta" do disco cheio

    void fit(int maxHeight);  // altura do conteúdo, limitada à tela (o meio rola)
    void applyPreview(Preview preview);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    class Body;
    enum class View { setup, running, done, failed };
    struct Hit {
        juce::Rectangle<int> area;
        std::function<void()> act;
    };

    void timerCallback() override;
    void refresh();                          // lê o motor, refaz os botões e a altura
    int content(juce::Graphics& g);          // desenha o meio e devolve a altura
    int setupContent(juce::Graphics& g);
    int runningContent(juce::Graphics& g);
    int endContent(juce::Graphics& g);
    View view() const;
    StemModel model() const;
    std::vector<std::string> ids() const;  // instrumentos ou peças da janela
    std::vector<std::string> marked() const;
    bool installed(StemModel model) const;
    juce::String blocked() const;            // por que Separar está desligado (vazio = pode)
    juce::String footerText() const;
    juce::String title() const;
    void start(bool gpu);
    void finishAndClose();
    juce::Rectangle<int> barArea() const { return bar_; }

    Backend* backend_;
    Target target_;
    StemStatus status_;
    std::set<std::string> off_;  // desmarcados
    int mode_ = 6;
    bool skip_ = true;
    bool gpu_ = true;
    bool hasGpu_ = true;
    bool recording_ = false;
    bool forced_ = false;  // snapshot: não lê o motor
    bool forcedMissing_ = false;
    juce::String error_;
    juce::Rectangle<int> bar_;  // barra de progresso, em coordenadas do corpo
    std::vector<Hit> hits_;     // cliques do corpo
    int contentHeight_ = 0;
    int maxHeight_ = 10000;
    int ticks_ = 0;

    std::unique_ptr<Body> body_;
    juce::Viewport viewport_;
    IconButton close_;
    KeyButton left_, middle_, main_;
    std::function<void()> leftAct_, middleAct_, mainAct_;
};
}  // namespace daw::ui
