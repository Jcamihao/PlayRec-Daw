#pragma once

#include <vector>

// Ordem da cadeia por arrasto (sem JUCE). As peças ficam lado a lado, com `gap` entre elas,
// começando em `origin`. Dado o centro x da peça arrastada, devolve o índice de destino
// dela na lista nova (0 a n-1). Igual a `from`: nada muda. -1: entrada inválida.
namespace daw::ui::chainorder {
int dropIndex(const std::vector<int>& widths, int gap, int origin, int from, int centreX);
// x do risco de destino com as peças ainda onde estavam (a arrastada deixa o buraco dela):
// para trás, antes da peça `to`; para a frente, depois dela. -1: nada muda ou entrada inválida.
int riskX(const std::vector<int>& widths, int gap, int origin, int from, int to);
}
