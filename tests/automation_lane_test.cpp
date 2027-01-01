// Teste standalone das contas da linha de automação (ui/timeline/AutomationLane.h). Sem JUCE.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/automation_lane_test.cpp -o <bin> && <bin>
#include "ui/timeline/AutomationLane.h"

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

bool near(double a, double b)
{
    return std::fabs(a - b) < 1e-6;
}
}  // namespace

int main()
{
    using namespace daw::ui::lane;
    check(near(snapBeats(3.4), 3.0) && near(snapBeats(3.6), 4.0), "encaixa em um tempo");
    check(near(snapBeats(-2.0), 0.0), "não passa do início");
    check(near(snapBeats(12.0, 4.0, 8.0), 8.0), "não passa do ponto seguinte");
    check(near(snapBeats(1.0, 4.0, 8.0), 4.0), "não passa do ponto anterior");
    check(near(snapBeats(5.0, 4.5, 4.75), 4.75), "vizinho fora da grade vale mais que a grade");
    check(near(valueAt(9.0, 0.0, 105.0), 1.0) && near(valueAt(96.0, 0.0, 105.0), 0.0), "margem de 9 px");
    check(near(valueAt(5.0, 0.0, 32.0), 1.0) && near(valueAt(500.0, 0.0, 32.0), 0.0), "margem de 5 px e limites");
    check(near(volumePosition(6.0), 1.0) && near(volumePosition(-100.0), 0.0), "extremos do fader");
    check(near(volumeDb(volumePosition(-12.0)), -12.0), "dB vai e volta");
    const std::vector<Pixel> line{{0.0, 50.0}, {100.0, 50.0}, {200.0, 150.0}};
    check(near(distanceToLine(line, {40.0, 58.0}), 8.0), "distância ao trecho reto");
    check(distanceToLine(line, {150.0, 100.0}) < 1e-6, "em cima do trecho inclinado");
    check(near(distanceToLine(line, {210.0, 150.0}), 10.0), "depois do fim");
    if (failures == 0) {
        std::printf("ok\n");
    }
    return failures == 0 ? 0 : 1;
}
