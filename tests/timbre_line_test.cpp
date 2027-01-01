// Regra da linha do timbre no cabeçalho da faixa (sem JUCE). Compilar: g++ -std=c++20 -Wall -Wextra -Werror -I. tests/timbre_line_test.cpp
#include "ui/timeline/timbres/TrackTimbreLine.h"

#include <cstdlib>
#include <iostream>

namespace {
int failures = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        ++failures;
        std::cerr << "FALHOU: " << what << '\n';
    }
}
}  // namespace

int main()
{
    using namespace daw::ui::timbres;
    check(lineModeFor(105.0f, true) == LineMode::full, "altura 105 com timbre: linha cheia");
    check(lineModeFor(88.0f, true) == LineMode::full, "88 px já é linha cheia");
    check(lineModeFor(87.9f, true) == LineMode::compact, "abaixo de 88 compacta");
    check(lineModeFor(56.0f, true) == LineMode::compact, "56 px compacta");
    check(lineModeFor(55.0f, true) == LineMode::none, "recolhida (menos de 56) não mostra");
    check(lineModeFor(105.0f, false) == LineMode::none, "faixa sem timbre não mostra");

    if (failures == 0) {
        std::cout << "timbre_line_test: ok\n";
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
