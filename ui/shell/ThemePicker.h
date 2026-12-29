#pragma once

#include "ui/theme/Theme.h"
#include "ui/widgets/KeyButton.h"

#include <functional>
#include <memory>
#include <vector>

namespace daw::ui {
// Seletor de tema (380 px) aberto pelo menu do projeto. Trocar é ao vivo.
class ThemePicker : public juce::Component {
public:
    static constexpr int kWidth = 380;

    ThemePicker();
    int preferredHeight() const;
    void refresh();

    std::function<void()> onClose;

    void paint(juce::Graphics& g) override;
    void resized() override;

    class Card : public juce::Component {
    public:
        Card(int themeIndex);
        void paint(juce::Graphics& g) override;
        void mouseUp(const juce::MouseEvent& e) override;
        void setSelected(bool selected) { selected_ = selected; repaint(); }

    private:
        int index_;
        bool selected_ = false;
    };

private:
    IconButton close_;
    std::vector<std::unique_ptr<Card>> cards_;
};
}  // namespace daw::ui
