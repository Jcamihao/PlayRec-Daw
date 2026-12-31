// g++ -std=c++20 -I. tests/mixer_footer_test.cpp
#include "ui/footer/FooterModel.h"
#include "ui/mixer/MixerScale.h"

#include <cassert>
#include <cstdio>

int main()
{
    using namespace daw::ui;
    assert(std::fabs(mixer::rulerPosition(0.0) - 0.89) < 1e-9);
    assert(std::fabs(mixer::rulerPosition(-3.0) - 0.845) < 1e-9);
    assert(mixer::rulerPosition(-200.0) == 0.0);
    assert(mixer::rulerDb(1.0) == 6.0 && mixer::rulerDb(0.0) == -100.0);
    for (const double db : {-80.0, -36.0, -9.5, -3.0, 0.0, 5.0}) {
        assert(std::fabs(mixer::rulerDb(mixer::rulerPosition(db)) - db) < 1e-6);
    }
    assert(mixer::effectRows(367.0, 4) == 2);  // painel padrão
    assert(mixer::effectRows(307.0, 4) == 1);  // janela baixa
    assert(mixer::effectRows(520.0, 0) == 1);
    assert(mixer::effectBoxHeight(1) == 146.0f && mixer::effectBoxHeight(20) == 206.0f);

    assert(footer::positionText(32.0) == "9.1.1");
    assert(footer::positionText(29.0) == "8.2.1");
    assert(footer::lengthText(32.0) == "8.0.0");
    assert(footer::clockText(32.0, 96.0) == "0:20");
    assert(footer::clockText(8.0, 96.0) == "0:05");
    std::puts("mixer_footer_test OK");
}
