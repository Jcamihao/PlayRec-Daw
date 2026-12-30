// Teste standalone da decisão do monitor (core/MonitorGate.h). Sem JUCE nem Tracktion.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/monitor_gate_test.cpp -o <bin> && <bin>
#include "core/MonitorGate.h"

#include <cstdio>
#include <initializer_list>

namespace {
int failures = 0;

void check(bool ok, const char* name)
{
    if (!ok) {
        ++failures;
        std::printf("FALHOU: %s\n", name);
    }
}

using daw::AudioSpan;
using daw::MonitorMode;
using daw::isOverAudio;
using daw::monitorAudible;

void testModes()
{
    for (bool playing : {false, true}) {
        for (bool over : {false, true}) {
            check(!monitorAudible(MonitorMode::off, playing, over), "off nunca toca");
            check(monitorAudible(MonitorMode::on, playing, over), "on sempre toca");
        }
    }
}

void testAutomatic()
{
    check(monitorAudible(MonitorMode::automatic, true, false), "auto tocando fora do clipe toca");
    check(!monitorAudible(MonitorMode::automatic, true, true), "auto tocando sobre clipe cala");
    check(monitorAudible(MonitorMode::automatic, false, true), "auto parado sobre clipe toca");
    check(monitorAudible(MonitorMode::automatic, false, false), "auto parado fora do clipe toca");
}

void testSpans()
{
    const AudioSpan spans[] = {{2.0, 4.0}, {10.0, 10.5}};
    const std::size_t n = 2;
    check(!isOverAudio(1.999, spans, n), "antes do início não está sobre clipe");
    check(isOverAudio(2.0, spans, n), "início exato entra");
    check(isOverAudio(3.999, spans, n), "dentro do clipe");
    check(!isOverAudio(4.0, spans, n), "fim exato sai");
    check(!isOverAudio(7.0, spans, n), "vão entre clipes fora");
    check(isOverAudio(10.25, spans, n), "segundo clipe");
    check(!isOverAudio(0.0, nullptr, 0), "sem clipes nunca está sobre");
}

void testZeroLength()
{
    const AudioSpan empty[] = {{5.0, 5.0}};
    check(!isOverAudio(5.0, empty, 1), "clipe de duração zero nunca cobre");
}

void testLoopWrap()
{
    // Loop de 0 a 8 s com clipe em 0 a 2 s: o playhead volta a 0 e passa por cima de novo.
    const AudioSpan spans[] = {{0.0, 2.0}};
    const double wrapped = 0.5;  // posição já reenrolada pelo transporte
    check(monitorAudible(MonitorMode::automatic, true, isOverAudio(wrapped, spans, 1)) == false,
          "loop volta ao clipe e auto cala");
    check(monitorAudible(MonitorMode::automatic, true, isOverAudio(6.0, spans, 1)),
          "loop fora do clipe auto toca");
}
}  // namespace

int main()
{
    testModes();
    testAutomatic();
    testSpans();
    testZeroLength();
    testLoopWrap();
    if (failures == 0) {
        std::printf("OK: monitor gate\n");
        return 0;
    }
    std::printf("%d falha(s)\n", failures);
    return 1;
}
