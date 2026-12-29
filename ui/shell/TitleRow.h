#pragma once

#include "ui/widgets/KeyButton.h"

#include <functional>

namespace daw::ui {
// Linha de título (24 px): nome do app, menu do projeto e controles da janela. Arrastável.
class TitleRow : public juce::Component {
public:
    class ProjectButton : public juce::Button {
    public:
        ProjectButton();
        void setLabel(const juce::String& name, bool unsaved);
        void setOpen(bool open) { open_ = open; repaint(); }
        int preferredWidth() const;
        void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;

    private:
        juce::String name_;
        bool unsaved_ = false;
        bool open_ = false;
    };

    TitleRow();

    void setProject(const juce::String& name, bool unsaved);
    void setMenuOpen(bool open) { projectButton_.setOpen(open); }

    std::function<void()> onMenu;
    std::function<void()> onMinimise;
    std::function<void()> onMaximise;
    std::function<void()> onClose;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;

private:
    ProjectButton projectButton_;
    IconButton minimise_, maximise_, close_;
    juce::ComponentDragger dragger_;
};
}  // namespace daw::ui
