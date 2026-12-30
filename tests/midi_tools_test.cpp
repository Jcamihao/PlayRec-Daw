// Teste standalone das ferramentas MIDI (core/MidiTools.h). Sem JUCE nem Tracktion.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/midi_tools_test.cpp -o <bin> && <bin>
#include "core/MidiTools.h"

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

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

daw::Note note(daw::Id id, int pitch, double start, double length, int velocity)
{
    return daw::Note{id, *daw::Pitch::from(pitch), daw::Beats{start}, daw::Beats{length}, *daw::Velocity::from(velocity)};
}

void testQuantiseSnaps()
{
    const auto out = daw::quantise({note(1, 60, 0.10, 1, 100), note(2, 62, 0.40, 1, 100)}, daw::Beats{0.25}, 1.0);
    check(out.ok(), "quantizar aceita grade válida");
    check(near(out.value()[0].start.value, 0.0), "0.10 cola em 0 na semicolcheia");
    check(near(out.value()[1].start.value, 0.5), "0.40 cola em 0.5 na semicolcheia");
    check(out.value()[0].id == 1 && out.value()[1].id == 2, "quantizar mantém id e ordem");
}

void testQuantiseStrength()
{
    const auto out = daw::quantise({note(1, 60, 0.20, 1, 100)}, daw::Beats{0.5}, 0.5);
    check(out.ok() && near(out.value()[0].start.value, 0.1), "força 0.5 anda metade do caminho (0.2 -> 0.1)");
    const auto none = daw::quantise({note(1, 60, 0.20, 1, 100)}, daw::Beats{0.5}, 0.0);
    check(none.ok() && near(none.value()[0].start.value, 0.2), "força 0 não mexe");
    check(!daw::quantise({}, daw::Beats{0.0}, 1.0).ok(), "grade zero recusada");
    check(!daw::quantise({}, daw::Beats{0.25}, 1.5).ok(), "força acima de 1 recusada");
    check(!daw::quantise({}, daw::Beats{0.25}, -0.1).ok(), "força negativa recusada");
}

void testTranspose()
{
    const auto up = daw::transpose({note(1, 60, 0, 1, 100)}, 7);
    check(up.ok() && up.value()[0].pitch.value() == 67, "transpor +7");
    const auto down = daw::transpose({note(1, 60, 0, 1, 100)}, -12);
    check(down.ok() && down.value()[0].pitch.value() == 48, "transpor -12");
    check(!daw::transpose({note(1, 120, 0, 1, 100)}, 10).ok(), "acima de 127 recusado");
    check(!daw::transpose({note(1, 5, 0, 1, 100)}, -6).ok(), "abaixo de 0 recusado");
    // Uma nota fora da faixa recusa o lote inteiro.
    const auto mixed = daw::transpose({note(1, 60, 0, 1, 100), note(2, 125, 1, 1, 100)}, 5);
    check(!mixed.ok(), "lote com nota fora da faixa recusado");
}

void testHumaniseDeterministic()
{
    const daw::Notes input{note(1, 60, 1.0, 1, 100), note(2, 64, 2.0, 1, 90)};
    const auto a = daw::humanise(input, daw::Beats{0.05}, 10, 42);
    const auto b = daw::humanise(input, daw::Beats{0.05}, 10, 42);
    const auto c = daw::humanise(input, daw::Beats{0.05}, 10, 43);
    check(a.ok() && b.ok() && c.ok(), "humanizar aceita parâmetros válidos");
    check(near(a.value()[0].start.value, b.value()[0].start.value), "mesma semente, mesmo início");
    check(a.value()[1].velocity.value() == b.value()[1].velocity.value(), "mesma semente, mesma velocidade");
    check(!near(a.value()[0].start.value, c.value()[0].start.value), "semente diferente muda o resultado");
}

void testHumaniseBounds()
{
    daw::Notes input;
    for (int i = 0; i < 500; ++i) {
        input.push_back(note(static_cast<daw::Id>(i + 1), 60, 0.0, 1, 1));
    }
    const auto out = daw::humanise(input, daw::Beats{0.1}, 127, 7);
    bool startsOk = out.ok();
    bool velocityOk = out.ok();
    if (out.ok()) {
        for (const auto& n : out.value()) {
            startsOk = startsOk && n.start.value >= 0.0 && n.start.value <= 0.1 + 1e-9;
            velocityOk = velocityOk && n.velocity.value() >= 1 && n.velocity.value() <= 127;
        }
    }
    check(startsOk, "início fica em 0..timing (nunca negativo)");
    check(velocityOk, "velocidade fica em 1..127");
    check(!daw::humanise({}, daw::Beats{-0.1}, 0, 1).ok(), "variação de tempo negativa recusada");
    check(!daw::humanise({}, daw::Beats{0.1}, 128, 1).ok(), "variação de velocidade acima de 127 recusada");
}
}  // namespace

int main()
{
    testQuantiseSnaps();
    testQuantiseStrength();
    testTranspose();
    testHumaniseDeterministic();
    testHumaniseBounds();
    if (failures == 0) {
        std::printf("midi_tools_test: todos passaram\n");
        return 0;
    }
    std::printf("midi_tools_test: %d falha(s)\n", failures);
    return 1;
}
