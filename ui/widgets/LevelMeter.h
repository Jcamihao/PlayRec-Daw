#pragma once

#include "ui/theme/ThemeStore.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>

// Medidor e escala de nível do mockup (fader 0 dB em 70,8%). Usado pelo timeline e pelo mixer.
namespace daw::ui::draw {
// Altura (em %) do fader e do medidor para um nível: 0 dB fica em 70,8%, como no design.
inline double heightOfDb(double db)
{
    return db <= -100.0 ? 0.0 : std::pow(10.0, (db - 6.0) / 40.0) * 100.0;
}

// Inverso de heightOfDb: posição do fader (0 a 1) para dB, limitada à faixa do Tracktion.
inline double dbOfPosition(double position)
{
    return position <= 0.0 ? -100.0 : std::clamp(40.0 * std::log10(position) + 6.0, -100.0, 6.0);
}

// Uma coluna do medidor: lâmpada de pico (lamp), barra acesa até o nível, traço do pico e divisões.
// A barra vai de bar.getY() até bar.getBottom(); o nível cresce a partir da base.
inline void drawMeter(juce::Graphics& g, juce::Rectangle<float> lamp, juce::Rectangle<float> bar, double levelDb,
                      double peakDb, bool clipping, juce::Colour peakLine)
{
    const float x = bar.getX();
    const float w = bar.getWidth();
    const float barBottom = bar.getBottom();
    const float barHeight = bar.getHeight();
    const auto level = static_cast<float>(std::clamp(heightOfDb(levelDb), 0.0, 100.0) / 100.0);
    const auto peak = static_cast<float>(std::min(97.0, heightOfDb(peakDb)) / 100.0);

    g.setColour(token(clipping ? "medidor-pico" : "medidor-fundo"));
    g.fillRoundedRectangle(lamp, 1.0f);
    g.setColour(token("medidor-fundo"));
    g.fillRoundedRectangle(bar, 1.0f);
    const auto band = [&](float from, float to, const char* colour) {
        const float lit = std::min(to, level);
        if (lit > from) {
            g.setColour(token(colour));
            g.fillRect(x, barBottom - lit * barHeight, w, (lit - from) * barHeight);
        }
    };
    band(0.0f, 0.501f, "medidor");
    band(0.501f, 0.708f, "medidor-alto");
    band(0.708f, 1.0f, "medidor-pico");
    if (peak > 0.0f) {
        g.setColour(peakLine);
        g.fillRect(x, barBottom - peak * barHeight - 3.0f, w, 3.0f);
    }
    g.setColour(token("medidor-fundo"));
    for (float d = 3.0f; d < barHeight; d += 5.0f) {
        g.fillRect(x, std::max(bar.getY(), barBottom - d - 2.0f), w, std::min(2.0f, barHeight - d));
    }
}
}  // namespace daw::ui::draw
