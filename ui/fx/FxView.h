#pragma once

#include "core/Id.h"
#include "core/Status.h"
#include "ui/fx/FxGraphs.h"
#include "ui/fx/FxKnob.h"
#include "ui/fx/FxModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// EQ 8: tipo, inclinação e ligada de cada banda para o padrão ou o preset (passo de desfazer se continuing).
void applyBandSettings(Backend& backend, Id effect, bool preset, bool continuing);

// Um efeito nativo na tela: peça compacta da cadeia (card) ou janela flutuante. Tudo vem de fx::Spec.
class FxView : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    static constexpr int kCardHeight = 228;

    FxView(Backend& backend, Id effect, const fx::Spec& spec, bool window);

    Id effect() const { return effect_; }
    int preferredWidth() const;
    int preferredHeight() const;
    void setTrack(const juce::String& label, juce::Colour fill, juce::Colour ink);  // etiqueta da janela
    // Relê o projeto. false = o efeito não existe mais (removido ou desfeito).
    bool refresh();

    std::function<void(const daw::Status&)> onStatus;
    std::function<void()> onChanged;  // fim de um gesto que escreveu no projeto
    std::function<void()> onOpen;     // peça: abrir a janela
    std::function<void()> onClose;    // janela: fechar
    std::function<void(int)> onShift; // peça: mover na cadeia (-1 ou +1)

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override;  // gabinete (.wav) e amp (.nam): arquivo solto na peça
    void filesDropped(const juce::StringArray& files, int x, int y) override;

private:
    struct Areas {
        juce::Rectangle<float> header, power, preset, previous, next, openWindow, menu, close;
    };
    Areas areas() const;
    void timerCallback() override;
    void set(int index, double shown, bool continuing);
    void apply(bool preset);  // todos os controles no padrão ou no preset, num passo de desfazer
    void toggle();
    void showPresets();
    void showMenu();
    void remove();
    bool matches(bool preset) const;
    void changed();
    double valueOf(const char* key) const;
    int lengthIndex() const;
    double currentBpm();
    bool figureClick(juce::Point<float> p);  // botões Figura / ms (janela do delay)
    void paintFigures(juce::Graphics& g);
    bool typeClick(juce::Point<float> p);  // botões Overdrive / Distortion (janela)
    void paintTypes(juce::Graphics& g);
    void setType(int type);
    bool bandClick(juce::Point<float> p);  // botões da banda escolhida (EQ 8, janela)
    void paintBands(juce::Graphics& g);
    void setBand(int band, const char* suffix, int value);
    juce::Rectangle<float> fileArea() const;  // área do arquivo do gabinete (peça ou janela)
    void paintFile(juce::Graphics& g) const;
    void showKnobState();
    const char* fileExtension() const;  // "wav", "nam" ou nulo (efeito sem arquivo)
    struct AmpAreas {
        juce::Rectangle<float> box, name, previous, next, load, graph, meter;
    };
    AmpAreas ampAreas() const;
    juce::Array<juce::File> siblingModels() const;
    void showModelMenu(const juce::Array<juce::File>& files);
    bool ampClick(juce::Point<float> p);
    void paintAmp(juce::Graphics& g) const;
    void chooseFile();
    void setFile(const juce::File& file);

    Backend& backend_;
    Id effect_;
    const fx::Spec& spec_;
    bool window_;
    bool on_ = true;
    bool preset_ = false;  // último preset escolhido
    int driveType_ = 0;    // 0 overdrive, 1 distortion (controle "type" do motor)
    int bandSel_ = 0;      // banda escolhida nos botões (EQ 8), 0 = banda 1
    std::array<fx::BandAjuste, fx::kEqBands> bands_{};  // tipo, inclinação e ligada de cada banda, lidos do motor
    EffectMeter meter_;
    fxgraph::History history_;
    std::vector<std::unique_ptr<FxKnob>> knobs_;
    juce::String trackLabel_;
    juce::Colour trackFill_, trackInk_;
    juce::ComponentDragger dragger_;
    bool dragging_ = false;
    fx::IrState irState_ = fx::IrState::empty;
    std::string irPath_;
    std::string irError_;
    std::string irDetail_;
    std::unique_ptr<juce::FileChooser> chooser_;
};
}  // namespace daw::ui
