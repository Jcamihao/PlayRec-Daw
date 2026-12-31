#pragma once

#include <algorithm>
#include <array>
#include <cmath>

// Réguas e medidas do mixer (mockups Mixer.dc.html e Canais.dc.html). C++ puro, com teste.
namespace daw::ui::mixer {
// Régua do painel de baixo e da Session: de 6 em 6 dB quase reta, mais apertada abaixo de -36. {dB, posição em %}.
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

// Inverso de rulerPosition, para o arrasto do triângulo; limitado à faixa do fader (-100 a +6).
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

// Linhas de efeito do canal no painel de baixo: o que a altura do painel deixa (2 em 395 px),
// sem passar do que o canal mais cheio usa (mais a linha do "+").
inline int effectRows(double panelHeight, int longestChain)
{
    const int fits = 1 + std::max(0, static_cast<int>(std::floor((panelHeight + 28.0 - 365.0) / 23.0)));
    return std::max(1, std::min(fits, 1 + longestChain));
}

// Altura da caixa de efeitos da tela cheia: 22 px por linha, entre 146 e 206.
inline float effectBoxHeight(int longestChain)
{
    return std::clamp(static_cast<float>(longestChain + 1) * 22.0f + 4.0f, 146.0f, 206.0f);
}
}  // namespace daw::ui::mixer
