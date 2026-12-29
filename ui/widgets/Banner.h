#pragma once

#include "ui/widgets/KeyButton.h"

#include <functional>

namespace daw::ui {
// Faixa de aviso (status, 40 px, no topo) ou erro flutuante (alert, 54 px).
class Banner : public juce::Component {
public:
    enum class Kind { status, alert };

    explicit Banner(Kind kind);

    void setMessage(const juce::String& message);
    void setActionText(const juce::String& text);  // vazio = sem botão
    int preferredHeight() const { return kind_ == Kind::status ? 40 : 54; }

    std::function<void()> onAction;
    std::function<void()> onClose;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    Kind kind_;
    juce::String message_;
    KeyButton action_;
    IconButton close_;
};
}  // namespace daw::ui
