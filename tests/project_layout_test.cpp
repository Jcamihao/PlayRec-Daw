// Regras da pasta do projeto (core/ProjectLayout.h).
// cl /std:c++20 /EHsc /utf-8 /I. tests/project_layout_test.cpp
#include "core/ProjectLayout.h"

#include <iostream>

namespace {
int failures = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        std::cerr << "FALHA " << what << '\n';
        ++failures;
    }
}
}  // namespace

int main()
{
    using std::filesystem::path;
    using daw::layout::levelsAbove;
    using daw::layout::projectFileFor;
    check(projectFileFor(path{"d/Musica.prc"}) == path{"d/Musica/Musica.prc"}, "cria a pasta com o nome");
    check(projectFileFor(path{"d/Musica/Musica.prc"}) == path{"d/Musica/Musica.prc"}, "não repete a pasta");
    check(projectFileFor(path{"d/musica/Musica"}) == path{"d/musica/Musica.prc"}, "sem extensão e outra caixa");
    check(projectFileFor(path{u8"d/Canção.prc"}) == path{u8"d/Canção/Canção.prc"}, "acentos");
    check(levelsAbove({"a.wav", "sub/b.wav"}) == 0, "tudo abaixo");
    check(levelsAbove({"../a.wav", "x/../../../b.wav"}) == 2, "sobe duas");
    check(levelsAbove({"C:/a.wav", "/b.wav"}) == 0, "absolutos não contam");
    std::cout << (failures == 0 ? "ok" : "falhou") << '\n';
    return failures == 0 ? 0 : 1;
}
