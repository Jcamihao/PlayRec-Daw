// Regra de nome repetido dos diálogos de timbre (sem JUCE). Compilar: g++ -std=c++20 -Wall -Wextra -Werror -I. tests/timbre_dialog_test.cpp
#include "ui/shell/timbres/TimbreDialogRules.h"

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
    daw::TimbreInfo base;
    base.id = "a";
    base.name = "Base de estrada";
    base.group = "Guitarra";
    const std::vector<daw::TimbreInfo> all{base};

    check(daw::ui::timbres::sameName(all, "base de estrada") != nullptr, "caixa diferente é o mesmo nome");
    check(daw::ui::timbres::sameName(all, "  Base de estrada  ") != nullptr, "espaços nas pontas são ignorados");
    check(daw::ui::timbres::sameName(all, "Base de estráda") != nullptr, "acento é ignorado");
    check(daw::ui::timbres::sameName(all, "Base de rua") == nullptr, "nome diferente não repete");
    check(daw::ui::timbres::sameName({}, "Base de estrada") == nullptr, "biblioteca vazia não repete");

    if (failures == 0) {
        std::cout << "timbre_dialog_test: ok\n";
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
