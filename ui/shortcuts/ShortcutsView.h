#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace daw::ui {
// "Atalhos de teclado" (design FolhaAtalhos.dc.html): tela cheia sobre o app, com rolagem.
// O texto, a ordem e as medidas vêm do design e estão em ShortcutsView.cpp. Esc e o x fecham;
// o Esc chega pela MainView, que é quem recebe as teclas enquanto a janela está aberta.
class ShortcutsView : public juce::Component {
public:
    ShortcutsView();
    ~ShortcutsView() override;
    std::function<void()> onClose;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    class Sheet;
    class CloseButton;
    juce::Viewport viewport_;
    std::unique_ptr<Sheet> sheet_;
    std::unique_ptr<CloseButton> close_;
};
}  // namespace daw::ui
