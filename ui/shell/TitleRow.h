#pragma once

#include "ui/widgets/KeyButton.h"

#include <array>
#include <functional>

namespace daw::ui {
// Barra de menus (24 px, mockup Transporte): nome do app, menus, nome do projeto ao centro e
// controles da janela. Arrastável.
class TitleRow : public juce::Component {
public:
    static constexpr int kMenuCount = 8;

    TitleRow();

    void setProject(const juce::String& name, bool unsaved);
    void setOpenMenu(int menu);  // -1: nenhum
    int menuX(int menu) const { return menus_[static_cast<size_t>(menu)].getX(); }

    std::function<void(int)> onMenu;       // clique num menu
    std::function<void(int)> onMenuHover;  // ponteiro num menu (troca o menu aberto)
    std::function<void()> onMinimise;
    std::function<void()> onMaximise;
    std::function<void()> onClose;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;

private:
    class MenuButton : public juce::Button {
    public:
        MenuButton() : juce::Button({}) { setWantsKeyboardFocus(false); }
        void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;
        void mouseEnter(const juce::MouseEvent& e) override;
        bool open = false;
        std::function<void()> onEnter;
    };

    std::array<MenuButton, kMenuCount> menus_;
    juce::String projectName_;
    bool unsaved_ = false;
    IconButton minimise_, maximise_, close_;
    juce::ComponentDragger dragger_;
};
}  // namespace daw::ui
