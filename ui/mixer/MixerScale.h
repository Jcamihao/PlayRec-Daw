#pragma once

#include "core/FaderScale.h"

#include <algorithm>
#include <array>
#include <cmath>

// Réguas e medidas do mixer (mockups Mixer.dc.html e Canais.dc.html). C++ puro, com teste.
namespace daw::ui::mixer {
// A régua em si está em core/FaderScale.h (vale também para o controle MIDI mapeado).
using daw::kRuler;
using daw::rulerDb;
using daw::rulerPosition;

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
