#pragma once

#include "core/Effect.h"

#include <juce_graphics/juce_graphics.h>

#include <array>
#include <cstddef>

// Desenhos grandes dos efeitos. Um Graph novo ganha a sua função aqui.
namespace daw::ui::fxgraph {
// Curva entrada x saída. full = peça da cadeia (com rótulos dos eixos).
void compressorCurve(juce::Graphics& g, juce::Rectangle<float> area, double thresholdDb, double ratio, bool on,
                     double inputDb, bool card);

// Últimos ~3 s de nível de entrada e saída, em dB.
struct History {
    static constexpr std::size_t size = 90;
    std::array<float, size> in{}, out{};
    History() { in.fill(-100.0f), out.fill(-100.0f); }
    void push(float inDb, float outDb);
};
void levelHistory(juce::Graphics& g, juce::Rectangle<float> area, const History& history, double thresholdDb, bool on);

// Entra, Reduz, Sai (janela).
void compressorMeters(juce::Graphics& g, juce::Rectangle<float> area, const EffectMeter& meter, bool on);
// Célula "Redução" da peça: barra que cresce da direita, 0 a 20 dB.
void reductionCell(juce::Graphics& g, juce::Rectangle<float> area, double reductionDb, bool on);
}  // namespace daw::ui::fxgraph
