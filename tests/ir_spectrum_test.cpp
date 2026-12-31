#include "core/IrSpectrum.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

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
    // um impulso unitário tem potência 1 em todas as raias: 0 dB plano
    const std::vector<double> flat(1025, 1.0);
    const auto db = daw::irBandDb(flat, 23.4375, {20.0, 100.0, 1000.0, 20000.0, 30000.0});
    bool zero = db.size() == 5;
    for (const double v : db) {
        zero = zero && std::abs(v) < 1e-9;
    }
    check(zero, "impulso: resposta plana em 0 dB, também fora das raias");

    // só as raias baixas têm energia: grave perto de 0 dB, agudo no piso
    std::vector<double> lows(1025, 0.0);
    for (std::size_t k = 0; k < 20; ++k) {
        lows[k] = 0.25;
    }
    const auto low = daw::irBandDb(lows, 23.4375, {100.0, 10000.0});
    check(std::abs(low[0] - 10.0 * std::log10(0.25)) < 1e-9 && low[1] == -100.0, "potência por banda e piso de -100 dB");

    check(daw::irBandDb({}, 23.4375, {1000.0})[0] == -100.0 && daw::irBandDb(flat, 0.0, {1000.0})[0] == -100.0,
          "sem dados: piso");

    if (failures == 0) {
        std::cout << "ir_spectrum_test OK\n";
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
