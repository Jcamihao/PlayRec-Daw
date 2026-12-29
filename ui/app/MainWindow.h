#pragma once

#include "ui/shell/MainView.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {
class Backend;
}

namespace daw::ui {
// Janela principal: sem barra nativa (o título é da MainView), redimensionável, abre dentro da área útil do monitor.
class MainWindow : public juce::DocumentWindow {
public:
    explicit MainWindow(Backend& backend);

    void closeButtonPressed() override;
    void requestQuit();

private:
    MainView* view_ = nullptr;  // dono: a própria janela
};
}  // namespace daw::ui
