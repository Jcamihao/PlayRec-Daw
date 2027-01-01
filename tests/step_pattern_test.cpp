// Teste standalone da validação da grade de passos (core/StepPattern.h). Sem JUCE nem Tracktion.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/step_pattern_test.cpp -o <bin> && <bin>
#include "core/StepPattern.h"

#include <cmath>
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

void testSteps()
{
    check(!daw::validStepCount(1), "um passo recusado");
    check(daw::validStepCount(2), "dois passos aceitos");
    check(daw::validStepCount(16), "dezesseis passos aceitos");
    check(daw::validStepCount(64), "sessenta e quatro passos aceitos");
    check(!daw::validStepCount(65), "sessenta e cinco passos recusados");
    check(!daw::validStepCount(0), "zero passos recusado");
}

void testLength()
{
    check(daw::validStepLength(daw::Beats{0.25}), "semicolcheia aceita");
    check(daw::validStepLength(daw::Beats{1.0 / 64.0}), "limite inferior aceito");
    check(!daw::validStepLength(daw::Beats{1.0 / 128.0}), "abaixo do limite recusado");
    check(!daw::validStepLength(daw::Beats{0.0}), "zero recusado");
    check(!daw::validStepLength(daw::Beats{-0.25}), "negativo recusado");
    check(!daw::validStepLength(daw::Beats{NAN}), "NaN recusado");
    check(!daw::validStepLength(daw::Beats{INFINITY}), "infinito recusado");
    check(!daw::validStepLength(daw::Beats{4.5}), "acima de 4 batidas recusado");
}

void testVelocity()
{
    check(!daw::validVelocity(0), "velocidade 0 recusada");
    check(daw::validVelocity(1) && daw::validVelocity(127), "limites 1 e 127 aceitos");
    check(!daw::validVelocity(128), "128 recusada");
}
}  // namespace

int main()
{
    testSteps();
    testLength();
    testVelocity();
    if (failures == 0) {
        std::printf("step_pattern_test: todos passaram\n");
        return 0;
    }
    std::printf("step_pattern_test: %d falha(s)\n", failures);
    return 1;
}
