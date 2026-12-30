#pragma once

#include "core/Id.h"
#include "core/Instrument.h"
#include "core/Status.h"
#include "ui/fx/FxKnob.h"
#include "ui/fx/FxModel.h"
#include "ui/instrument/InstrumentModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// Moldura comum do Drum rack e do Sampler SFZ: peça da cadeia (cardWidth x 228) ou janela (900 x 480).
// Cabeçalho, ligar/desligar, menu e rodapé ficam aqui; o miolo é de cada tela.
class InstrumentView : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    static constexpr int kCardHeight = 228;
    static constexpr int kWindowWidth = 900;
    static constexpr int kWindowHeight = 480;

    Id instrument() const { return id_; }
    int preferredWidth() const { return window_ ? kWindowWidth : cardWidth_; }
    void setTrack(const juce::String& label, juce::Colour fill, juce::Colour ink);  // etiqueta da janela
    bool refresh();  // relê o projeto; false = o instrumento não existe mais

    std::function<void(const daw::Status&)> onStatus;
    std::function<void()> onChanged;  // fim de um gesto que escreveu no projeto
    std::function<void()> onOpen;     // peça: abrir a janela
    std::function<void()> onClose;    // janela: fechar
    std::function<void(juce::Point<int>)> onSwap;  // peça: trocar o instrumento; ponto onde o menu abre

    void paint(juce::Graphics& g) override;
    void resized() override { layoutBody(); }
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragMove(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

protected:
    InstrumentView(Backend& backend, Id id, bool window, int cardWidth, const char* title);

    virtual void paintBody(juce::Graphics& g) = 0;
    virtual void layoutBody() = 0;
    virtual void refreshBody() = 0;  // info_ acabou de ser relido
    virtual bool bodyMouseDown(const juce::MouseEvent& e) = 0;
    virtual void bodyMouseUp() {}
    virtual bool acceptsFile(const juce::File& file) const = 0;
    virtual void dragOver(juce::Point<int>) {}
    virtual void dragEnd() {}
    virtual void dropFile(const juce::File& file, juce::Point<int> at) = 0;
    virtual juce::String footerText() const = 0;
    virtual juce::String footerSide() const = 0;

    std::unique_ptr<FxKnob> makeKnob(const fx::Control& control);
    void report(const daw::Status& status);
    void changed();  // relê e avisa quem hospeda

    static juce::String utf8(const std::string& text) { return juce::String::fromUTF8(text.c_str()); }
    static void paintButton(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool strong = false);
    static void paintChevron(juce::Graphics& g, juce::Rectangle<float> r, bool right);
    static void paintDashed(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour, float thickness = 1.0f);

    Backend& backend_;
    Id id_;
    bool window_;
    InstrumentInfo info_;
    std::array<bool, 128> playing_{};

private:
    void timerCallback() override;
    std::string signature() const;
    juce::Rectangle<float> powerArea() const;
    juce::Rectangle<float> menuArea() const;
    juce::Rectangle<float> openArea() const;
    juce::Rectangle<float> swapArea() const;
    juce::Rectangle<float> closeArea() const;
    juce::Rectangle<float> defaultsArea() const;
    void showMenu();

    int cardWidth_;
    juce::String title_, trackLabel_;
    juce::Colour trackFill_, trackInk_;
    juce::ComponentDragger dragger_;
    bool dragging_ = false;
    std::string signature_;
};
}  // namespace daw::ui
