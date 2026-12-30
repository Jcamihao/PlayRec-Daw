// Teste standalone da ordem por arrasto da cadeia (ui/chain/ChainOrder.h). Sem JUCE.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/chain_order_test.cpp ui/chain/ChainOrder.cpp -o <bin> && <bin>
#include "ui/chain/ChainOrder.h"

#include <cstdio>

namespace {
int failures = 0;

void check(bool ok, const char* name)
{
    if (!ok) {
        ++failures;
        std::printf("FALHOU: %s\n", name);
    }
}

using daw::ui::chainorder::dropIndex;

void testSoltaNoMesmoLugar()
{
    const std::vector<int> w{100, 100, 100};  // centros: 54, 166, 278 (gap 12, origem 4)
    check(dropIndex(w, 12, 4, 0, 54) == 0, "peça solta onde está: nada muda");
    check(dropIndex(w, 12, 4, 1, 166) == 1, "peça do meio solta onde está: nada muda");
    check(dropIndex(w, 12, 4, 2, 278) == 2, "última solta onde está: nada muda");
}

void testParaFrente()
{
    const std::vector<int> w{100, 100, 100};
    check(dropIndex(w, 12, 4, 0, 200) == 1, "da 1 para depois da 2 (centro 200 passa do centro 166)");
    check(dropIndex(w, 12, 4, 0, 300) == 2, "da 1 para o fim");
}

void testParaTras()
{
    const std::vector<int> w{100, 100, 100};
    check(dropIndex(w, 12, 4, 2, 50) == 0, "da última para o início");
    check(dropIndex(w, 12, 4, 2, 120) == 1, "da última para o meio (centro 120 passa do 54, não do 166)");
}

void testLarguras()
{
    const std::vector<int> w{50, 200, 80};  // centros: 29, 166, 318
    check(dropIndex(w, 12, 4, 2, 60) == 1, "larguras diferentes: centro 60 cai depois da primeira");
    check(dropIndex(w, 12, 4, 2, 20) == 0, "larguras diferentes: centro 20 cai no início");
}

void testIgualNaoConta()
{
    const std::vector<int> w{100, 100, 100};
    check(dropIndex(w, 12, 4, 0, 166) == 0, "centro igual ao de outra peça não passa dela");
}

void testRisco()
{
    using daw::ui::chainorder::riskX;
    const std::vector<int> w{50, 200, 80};  // bordas esquerdas: 4, 66, 278
    check(riskX(w, 12, 4, 0, 1) == 272, "para a frente: depois da peça de destino, contando o buraco da arrastada");
    check(riskX(w, 12, 4, 0, 2) == 364, "para o fim");
    check(riskX(w, 12, 4, 2, 0) == -2, "para o início");
    check(riskX(w, 12, 4, 2, 1) == 60, "para trás: antes da peça de destino");
    check(riskX(w, 12, 4, 1, 1) == -1, "nada muda: sem risco");
    check(riskX(w, 12, 4, 0, 3) == -1, "destino fora da lista");
}

void testInvalido()
{
    check(dropIndex({}, 12, 4, 0, 10) == -1, "lista vazia: -1");
    check(dropIndex({100}, 12, 4, 1, 10) == -1, "origem fora da lista: -1");
    check(dropIndex({100}, 12, 4, -1, 10) == -1, "origem negativa: -1");
    check(dropIndex({100}, 12, 4, 0, 10) == 0, "uma peça só: sempre 0");
}
}  // namespace

int main()
{
    testSoltaNoMesmoLugar();
    testParaFrente();
    testParaTras();
    testLarguras();
    testIgualNaoConta();
    testRisco();
    testInvalido();
    if (failures == 0) {
        std::printf("chain_order_test: ok\n");
    }
    return failures == 0 ? 0 : 1;
}
