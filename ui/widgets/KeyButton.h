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
        float size = 16.0f;

        static Part ofIcon(Icon icon, float size = 16.0f);
        static Part ofText(juce::String text);
        static Part ofChevron();
    };

    explicit KeyButton(const juce::String& name);

    void setParts(std::vector<Part> parts);
    void setRole(Role role);
    void setFixedWidth(int width) { fixedWidth_ = width; }
    void setPadding(int px) { padding_ = px; }
    void setTextPx(float px) { textPx_ = px; }
    // Barra de transporte (mockup): raio 1, vão 5 e padding 7.
    void setBarStyle() { radius_ = 1.0f; gap_ = 5.0f; padding_ = 7; }
    // data-liso do mockup: sem contorno nem lâmpada; parado não tem fundo.
    void setFlat() { flat_ = true; }
    int preferredWidth() const;

    void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;

private:
    bool pressedLook() const;

    std::vector<Part> parts_;
    Role role_ = Role::normal;
    int fixedWidth_ = 0;
    int padding_ = 8;
    float textPx_ = 12.0f;
    float radius_ = 2.0f;  // 2 * cantos (cantos = 1)
    float gap_ = 6.0f;
    bool flat_ = false;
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
