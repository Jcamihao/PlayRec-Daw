#include "core/MidiTools.h"
#include "core/PianoRoll.h"

#include <cstdio>
#include <cstdlib>

using namespace daw;

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FALHOU: %s\n", what);
        std::exit(1);
    }
}

static Note note(int pitch, double start, double length, int velocity = 100)
{
    return Note{0, *Pitch::from(pitch), Beats{start}, Beats{length}, *Velocity::from(velocity)};
}

int main()
{
    const std::vector<Note> notes{note(60, 0.0, 1.0, 50), note(64, 2.0, 1.0, 100)};
    roll::View view{400.0f, 100.0f, 0.0, 4.0, roll::rowsFor(notes, true, 0, 0)};
    check(view.rows == std::vector<int>{64, 60}, "só as usadas, de cima para baixo");
    check(view.xOf(2.0) == 200.0f && view.beatAt(100.0f) == 1.0, "tempo e x");
    check(view.pitchAt(10.0f) == 64 && view.pitchAt(90.0f) == 60, "linha e altura");
    check(roll::hitNote(view, notes, 210.0f, 10.0f).index == 1, "acerta a nota");
    check(roll::hitNote(view, notes, 298.0f, 10.0f).edge, "borda direita");
    check(roll::hitNote(view, notes, 150.0f, 10.0f).index == -1, "vazio");
    check(roll::rowsFor(notes, false, 127, 4) == std::vector<int>({127, 126, 125, 124}), "janela de alturas");
    check(roll::rowsFor({}, true, 0, 2) == std::vector<int>({1, 0}), "sem notas: janela, sem passar do 0");

    const auto created = roll::noteAt(1.3, 62, 0.25, false, 4.0);
    check(created.start.value == 1.25 && created.length.value == 0.25, "cria na célula");
    check(roll::noteAt(1.3, 62, 0.25, true, 4.0).start.value == 1.3, "cria livre");
    check(roll::noteAt(9.0, 62, 1.0, false, 4.0).start.value < 4.0, "cria dentro do clipe");

    const auto movedNote = roll::moved(notes[0], 0.3, 2, 0.25, false, 4.0);
    check(movedNote.start.value == 0.25 && movedNote.pitch.value() == 62, "move pela grade");
    check(roll::moved(notes[0], -5.0, -100, 0.25, false, 4.0).pitch.value() == 0, "limites");
    check(roll::resized(notes[0], 1.6, 0.25, false).length.value == 1.5, "redimensiona");
    check(roll::resized(notes[0], -1.0, 0.25, false).length.value == 0.25, "nunca some");

    const auto tied = legato(notes, Beats{4.0}).value();
    check(tied[0].length.value == 2.0 && tied[1].length.value == 2.0, "ligar notas");
    const auto back = reverse(notes).value();
    check(back[0].start.value == 2.0 && back[1].start.value == 0.0, "inverter");
    check(stretch(notes, 2.0).value()[1].start.value == 4.0, "dobro");
    const auto ranged = velocityRange(notes, 80, 90).value();
    check(ranged[0].velocity.value() == 80 && ranged[1].velocity.value() == 90, "velocity de até");
    const auto ramp = velocityRamp(notes, 120, 20).value();
    check(ramp[0].velocity.value() == 120 && ramp[1].velocity.value() == 20, "subida");
    check(!velocityRange(notes, 90, 80).ok(), "intervalo inválido");
    std::puts("ok");
}
