#pragma once

#include "core/Id.h"
#include "core/Status.h"
#include "ui/fx/FxGraphs.h"
#include "ui/fx/FxKnob.h"
#include "ui/fx/FxModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// Cola entre uma tela de efeito e o Backend: botões, ligado/desligado, preset, arquivo (IR ou .nam) e medidor.
// A tela (FxView ou a janela do amp) herda daqui e cuida só de desenho e cliques.
class FxGlue : public juce::Component, public juce::FileDragAndDropTarget, protected juce::Timer {
public:
    Id effect() const { return effect_; }
    virtual int preferredWidth() const = 0;
    virtual int preferredHeight() const = 0;
    void setTrack(const juce::String& label, juce::Colour fill, juce::Colour ink);  // etiqueta da janela
    // Relê o projeto. false = o efeito não existe mais (removido ou desfeito).
    bool refresh();

    static juce::File ampLibrary();                  // pasta de modelos do amp
    static juce::Array<juce::File> libraryModels();  // os .nam dela, na ordem da lista
    static juce::File libraryOverride;               // só o snapshot usa: outra pasta no lugar
    static bool demoSignal;                          // só o snapshot usa: telas nascem com um sinal de exemplo
    static bool demoLoading;                         // só o snapshot usa: o amp aparece carregando, em 40%

    std::function<void(const daw::Status&)> onStatus;
    std::function<void()> onChanged;  // fim de um gesto que escreveu no projeto
    std::function<void()> onOpen;     // peça: abrir a janela
    std::function<void()> onClose;    // janela: fechar
    std::function<void(int)> onShift; // peça: mover na cadeia (-1 ou +1)

    bool isInterestedInFileDrag(const juce::StringArray& files) override;  // gabinete (.wav) e amp (.nam): arquivo solto na peça
    void filesDropped(const juce::StringArray& files, int x, int y) override;

protected:
    FxGlue(Backend& backend, Id effect, const fx::Spec& spec, bool window, bool largeKnobs);

    // Pontos de extensão de quem tem dados além dos botões (curva dos EQs).
    virtual void readExtra() {}
    virtual void resetExtra(bool) {}
    virtual bool matches(bool preset) const;  // botões no padrão (false) ou no preset (true)

    void timerCallback() override;
    void set(int index, double shown, bool continuing);
    void apply(bool preset);  // todos os controles no padrão ou no preset, num passo de desfazer
    void toggle();
    void showPresets();
    void showMenu();
    void remove();
    void changed();
    double valueOf(const char* key) const;
    void showKnobState();
    void fillDemoSignal();
    const char* fileExtension() const;  // "wav", "nam" ou nulo (efeito sem arquivo)
    juce::Array<juce::File> siblingModels() const;
    void showModelMenu(const juce::Array<juce::File>& files);
    void chooseFile();
    void setFile(const juce::File& file);
    void removeFile();
    void cancelLoad();
    bool loading() const { return loadPercent_ >= 0; }  // amp carregando em segundo plano
    const std::string& shownPath() const { return loading() ? loadPath_ : irPath_; }
    void readLoad();

    Backend& backend_;
    Id effect_;
    const fx::Spec& spec_;
    bool window_;
    bool on_ = true;
    bool preset_ = false;  // último preset escolhido
    int driveType_ = 0;    // 0 overdrive, 1 distortion (controle "type" do motor)
    EffectMeter meter_;
    fxgraph::History history_;
    std::vector<std::unique_ptr<FxKnob>> knobs_;
    std::unique_ptr<FxKnob> outKnob_;  // EQ 8 e gráficos: ganho de saída
    juce::String trackLabel_;
    juce::Colour trackFill_, trackInk_;
    fx::IrState irState_ = fx::IrState::empty;
    std::string irPath_;
    std::string irError_;
    std::string irDetail_;  // modelo do amp: linha da janela
    std::string irBrief_;   // e da peça
    int loadPercent_ = -1;  // -1: nada carregando
    std::string loadPath_;
    std::string irInfoText_;  // taxa e duração do IR carregado
    std::unique_ptr<juce::FileChooser> chooser_;
    std::vector<double> response_;  // dB de cada frequência de fx::eqFreqs() (EQ), lido do motor
};
}  // namespace daw::ui
