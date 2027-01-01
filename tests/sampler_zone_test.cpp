// Teste standalone da validação de zona do sampler (core/Sampler.h). Sem JUCE nem Tracktion.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/sampler_zone_test.cpp -o <bin> && <bin>
#include "core/Sampler.h"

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

void testZoneNotes()
{
    check(daw::validZoneNotes(36, 36, 36), "pad de bateria (baixa = raiz = alta) aceito");
    check(daw::validZoneNotes(0, 60, 127), "faixa inteira aceita");
    check(!daw::validZoneNotes(61, 60, 72), "raiz abaixo da baixa recusada");
    check(!daw::validZoneNotes(60, 72, 70), "raiz acima da alta recusada");
    check(!daw::validZoneNotes(-1, 0, 10), "baixa negativa recusada");
    check(!daw::validZoneNotes(0, 0, 128), "alta acima de 127 recusada");
}
}  // namespace

int main()
{
    testZoneNotes();
    if (failures == 0) {
        std::printf("sampler_zone_test: todos passaram\n");
        return 0;
    }
    std::printf("sampler_zone_test: %d falha(s)\n", failures);
    return 1;
}
