#pragma once

#include "ui/widgets/Icons.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>
#include <vector>

namespace daw::ui {
// Tecla do transporte (classe .tecla do mockup). O papel define cores e se fica acesa.
class KeyButton : public juce::Button {
public:
    enum class Role { normal, dim, on, play, armed, rec, disabled, alert, solidAlert, solid, active };

    struct Part {
        enum class Kind { icon, text, chevron };
        Kind kind;
        Icon icon = Icon::play;
        juce::String text;
        bool onlyWide = false;  // some no modo compacto (classe .larga)
        float size = 16.0f;

        static Part ofIcon(Icon icon, float size = 16.0f, bool onlyWide = false);
        static Part ofText(juce::String text, bool onlyWide = false);
        static Part ofChevron();
    };

    explicit KeyButton(const juce::String& name);

    void setParts(std::vector<Part> parts);
    void setRole(Role role);
    void setCompact(bool compact);
    void setFixedWidth(int width) { fixedWidth_ = width; }
    void setPadding(int px) { padding_ = px; }
    void setTextPx(float px) { textPx_ = px; }
    int preferredWidth() const;

    void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;

private:
    bool pressedLook() const;
    std::vector<Part> visibleParts() const;

    std::vector<Part> parts_;
    Role role_ = Role::normal;
    bool compact_ = false;
    int fixedWidth_ = 0;
    int padding_ = 8;
    float textPx_ = 12.0f;
};

// Botão só de ícone sem tecla (controles da janela, fechar diálogo).
class IconButton : public juce::Button {
public:
    IconButton(Icon icon, const juce::String& name);
    void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;

private:
    Icon icon_;
};
}  // namespace daw::ui
