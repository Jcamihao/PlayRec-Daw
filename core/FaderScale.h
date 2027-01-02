#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

// Régua dos faders (mockups Mixer.dc.html e Canais.dc.html): de 6 em 6 dB quase reta, mais apertada
// abaixo de -36. A mesma para a tela e para um controle MIDI mapeado. {dB, posição em %}.
namespace daw {
inline constexpr std::array<std::array<double, 2>, 13> kRuler{{{6, 98}, {0, 89}, {-6, 80}, {-12, 71}, {-18, 62},
                                                             {-24, 53}, {-30, 44}, {-36, 35.5}, {-42, 28}, {-48, 21},
                                                             {-54, 14.5}, {-60, 8.5}, {-100, 0}}};

// Posição de 0 a 1 na régua.
inline double rulerPosition(double db)
{
    if (db >= 6.0) {
        return std::min(100.0, 98.0 + (db - 6.0)) / 100.0;
    }
    if (db <= -100.0) {
        return 0.0;
    }
    std::size_t i = 1;
    while (db < kRuler[i][0]) {
        ++i;
    }
    const auto [low, lowAt] = kRuler[i];
    const auto [high, highAt] = kRuler[i - 1];
    return (lowAt + (db - low) / (high - low) * (highAt - lowAt)) / 100.0;
}

// Inverso de rulerPosition; limitado à faixa do fader (-100 a +6).
inline double rulerDb(double position)
{
    const double at = position * 100.0;
    if (at <= 0.0) {
        return -100.0;
    }
    if (at >= kRuler.front()[1]) {
        return 6.0;
    }
    std::size_t i = 1;
    while (at < kRuler[i][1]) {
        ++i;
    }
    const auto [low, lowAt] = kRuler[i];
    const auto [high, highAt] = kRuler[i - 1];
    return low + (at - lowAt) / (highAt - lowAt) * (high - low);
}
}  // namespace daw
