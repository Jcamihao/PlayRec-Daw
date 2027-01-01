#include "core/IrSpectrum.h"
#include "core/SweepResponse.h"

#include <cstdlib>
#include <iostream>

namespace {
int failures = 0;

void check(bool condition, const char* what)
{
    if (!condition) {
        std::cerr << "FALHOU: " << what << '\n';
        ++failures;
    }
}
}  // namespace

int main()
{
    const double rate = 48000.0;
    const double binHz = rate / static_cast<double>(daw::kSweepFft);
    const std::vector<double> freqs{50.0, 200.0, 1000.0, 5000.0, 15000.0};
    const auto in = daw::makeSweep(rate);

    auto twice = in;
    for (float& v : twice) {
        v *= 2.0f;
    }
    for (const double db : daw::irBandDb(daw::transferPower(in, twice), binHz, freqs)) {
        check(std::abs(db - 6.0206) < 0.05, "ganho 2 aparece como +6 dB em toda a faixa");
    }

    // passa-baixas de um polo perto de 1 kHz: graves em 0 dB, agudos bem abaixo
    auto low = in;
    float state = 0.0f;
    for (float& v : low) {
        state += 0.1227f * (v - state);
        v = state;
    }
    const auto db = daw::irBandDb(daw::transferPower(in, low), binHz, freqs);
    check(std::abs(db[0]) < 0.5, "passa-baixas: grave passa");
    check(db[3] < -12.0 && db[4] < db[3], "passa-baixas: agudo cai");

    const auto silent = daw::transferPower({}, {});
    check(silent.size() == daw::kSweepFft / 2 + 1 && silent.front() == 0.0, "sem sinal: zero, sem divisão por zero");

    if (failures == 0) {
        std::cout << "sweep_response_test ok\n";
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
