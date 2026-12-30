// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/instrument_model_test.cpp
#include "ui/fx/FxModel.h"
#include "ui/instrument/InstrumentModel.h"

#include <cassert>
#include <iostream>

int main()
{
    using namespace daw::ui::instrument;
    assert(noteName(36) == "C2" && noteName(51) == "D#3" && noteName(60) == "C4");
    assert(padAt(3, 0) == 0 && padAt(0, 3) == 15 && padAt(3, 2) == 2);
    assert(isBlackKey(61) && !isBlackKey(64));
    assert(whiteKeysBefore(48, 60) == 7 && whiteKeysBefore(48, 97) == 29);
    assert(memoryText(412ull << 20) == "412 MB" && memoryText(10) == "1 MB" && memoryText(0) == "0 MB");

    std::array<daw::KeyZone, 128> zones{};
    assert(missingRange(zones).empty());
    zones[73] = zones[76] = daw::KeyZone::missingSample;
    assert(missingRange(zones) == "de C#5 a E5");
    assert(missingText(1) == "Falta 1 amostra" && missingText(12) == "Faltam 12 amostras");

    const auto e = envelope(1.0, 1000.0, 100.0, 300.0);
    assert(e.attackEnd < e.decayEnd && e.decayEnd < e.holdEnd && e.holdEnd < e.releaseEnd && e.releaseEnd <= 1.0);
    assert(e.sustain == 1.0);
    assert(envelope(5000.0, 10000.0, 0.0, 10000.0).releaseEnd <= 1.0);

    using daw::ui::fx::Unit;
    using daw::ui::fx::format;
    using daw::ui::fx::parse;
    assert(format(Unit::pan, 0.0) == "C" && format(Unit::pan, -18.0) == "E18" && format(Unit::pan, 25.0) == "D25");
    assert(format(Unit::semitones, 0.0) == "0 st" && format(Unit::semitones, 12.0) == "+12 st");
    assert(*parse(Unit::pan, "E18") == -18.0 && *parse(Unit::pan, "D25") == 25.0 && *parse(Unit::pan, "C") == 0.0);
    assert(format(Unit::cents, 8.0) == "+8 ct");
    std::cout << "instrument_model: ok\n";
}
