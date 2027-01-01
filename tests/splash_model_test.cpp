// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/splash_model_test.cpp
#include "ui/splash/SplashModel.h"

#include <cassert>

using namespace daw::ui::splash;

int main()
{
    assert(stageText(Stage::project, "") == "Preparando um projeto vazio...");
    assert(stageText(Stage::project, "Estrada") == "Abrindo Estrada...");
    assert(!shouldClose(900, true, false, false) && shouldClose(1000, true, false, false));
    assert(!shouldClose(2000, true, true, false) && shouldClose(2500, true, true, false));
    assert(!shouldClose(9000, false, false, false) && shouldClose(0, false, true, true));
}
