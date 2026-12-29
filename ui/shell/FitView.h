#pragma once

#include "ui/shell/MainView.h"

#include <algorithm>
#include <memory>

namespace daw::ui {
// Envolve a tela: abaixo do mínimo do design (1280x720 lógicos) reduz tudo por igual, sem cortar controle.
class FitView : public juce::Component {
public:
    static constexpr int kDesignWidth = 1280;
    static constexpr int kDesignHeight = 720;

    explicit FitView(Backend& backend) : view_(std::make_unique<MainView>(backend)) { addAndMakeVisible(*view_); }

    MainView& view() { return *view_; }

    // Atalho que chegar com o foco na moldura também vale.
    bool keyPressed(const juce::KeyPress& key) override { return view_->keyPressed(key); }

    void resized() override
    {
        if (getWidth() <= 0 || getHeight() <= 0) {
            return;
        }
        const float scale = std::min({1.0f, static_cast<float>(getWidth()) / kDesignWidth,
                                      static_cast<float>(getHeight()) / kDesignHeight});
        view_->setSmallScreen(getWidth() < kDesignWidth);
        view_->setTransform(juce::AffineTransform::scale(scale));
        view_->setBounds(0, 0, juce::roundToInt(static_cast<float>(getWidth()) / scale),
                         juce::roundToInt(static_cast<float>(getHeight()) / scale));
    }

private:
    std::unique_ptr<MainView> view_;
};
}  // namespace daw::ui
