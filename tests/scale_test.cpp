// Teste standalone da trava de escala (core/Scale.h). Sem JUCE nem Tracktion.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/scale_test.cpp -o <bin> && <bin>
#include "core/Scale.h"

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

using daw::ScaleType;

void testInScale()
{
    // Dó maior: dó, ré, mi, fá, sol, lá, si (sem sustenido).
    check(daw::inScale(60, 0, ScaleType::major), "dó está em dó maior");
    check(daw::inScale(64, 0, ScaleType::major), "mi está em dó maior");
    check(!daw::inScale(61, 0, ScaleType::major), "dó# não está em dó maior");
    check(daw::inScale(72, 0, ScaleType::major), "oitava acima conta");
    // Lá menor natural: lá, si, dó, ré, mi, fá, sol. Raiz 9.
    check(daw::inScale(69, 9, ScaleType::minor), "lá está em lá menor");
    check(!daw::inScale(68, 9, ScaleType::minor), "sol# não está em lá menor");
    // Pentatônica de dó maior: 0 2 4 7 9.
    check(!daw::inScale(65, 0, ScaleType::pentatonicMajor), "fá não está na pentatônica maior de dó");
    check(daw::inScale(67, 0, ScaleType::pentatonicMajor), "sol está na pentatônica maior de dó");
}

void testSnap()
{
    check(daw::snapToScale(61, 0, ScaleType::major) == 60, "dó# desce para dó (empate vai para baixo)");
    check(daw::snapToScale(66, 0, ScaleType::major) == 65, "fá# desce para fá (empate)");
    check(daw::snapToScale(68, 0, ScaleType::major) == 67, "sol# desce para sol");
    check(daw::snapToScale(60, 0, ScaleType::major) == 60, "nota que já está na escala não muda");
    check(daw::snapToScale(127, 0, ScaleType::major) <= 127, "nunca passa de 127");
    check(daw::snapToScale(0, 1, ScaleType::major) >= 0, "nunca fica abaixo de 0");
    check(daw::snapToScale(126, 1, ScaleType::pentatonicMinor) <= 127, "borda alta sempre dentro de 0..127");
}

void testSnapNotes()
{
    using daw::Beats;
    using daw::Note;
    const daw::Notes input{
        Note{1, *daw::Pitch::from(61), Beats{0.5}, Beats{1.0}, *daw::Velocity::from(90)},
        Note{2, *daw::Pitch::from(64), Beats{1.5}, Beats{0.5}, *daw::Velocity::from(70)},
    };
    const auto out = daw::snapNotes(input, 0, ScaleType::major);
    check(out.ok(), "snapNotes aceita escala válida");
    check(out.value()[0].pitch.value() == 60 && out.value()[1].pitch.value() == 64, "snapNotes puxa só o que está fora");
    check(out.value()[0].start.value == 0.5 && out.value()[0].length.value == 1.0, "snapNotes não mexe em início e duração");
    check(out.value()[0].velocity.value() == 90 && out.value()[0].id == 1, "snapNotes não mexe em velocidade nem id");
}

void testNames()
{
    check(daw::scaleFromName("major") == ScaleType::major, "nome major");
    check(daw::scaleFromName("minor-pentatonic") == ScaleType::pentatonicMinor, "nome minor-pentatonic");
    check(!daw::scaleFromName("cigana").has_value(), "nome desconhecido recusado");
}
}  // namespace

int main()
{
    testInScale();
    testSnap();
    testSnapNotes();
    testNames();
    if (failures == 0) {
        std::printf("scale_test: todos passaram\n");
        return 0;
    }
    std::printf("scale_test: %d falha(s)\n", failures);
    return 1;
}
