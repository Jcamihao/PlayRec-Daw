// Teste standalone do core de áudio (core/AudioSetup.h). Sem JUCE nem Tracktion.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/audio_setup_test.cpp -o <bin> && <bin>
#include "core/AudioSetup.h"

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

bool near(double a, double b) { return a > b - 1e-9 && a < b + 1e-9; }

void testDriverNames()
{
    using daw::DriverKind;
    check(daw::parseDriver("wasapi") == DriverKind::Wasapi, "wasapi");
    check(daw::parseDriver("wasapi-ll") == DriverKind::WasapiLowLatency, "wasapi-ll");
    check(daw::parseDriver("asio") == DriverKind::Asio, "asio");
    check(!daw::parseDriver("ASIO").has_value(), "nome é minúsculo");
    check(!daw::parseDriver("exclusive").has_value(), "exclusivo não é exposto");
    check(!daw::parseDriver("").has_value(), "vazio recusado");
    for (const auto kind : {DriverKind::Wasapi, DriverKind::WasapiLowLatency, DriverKind::Asio}) {
        check(daw::parseDriver(daw::driverName(kind)) == kind, "ida e volta do nome");
        check(!daw::driverLabel(kind).empty(), "rótulo não vazio");
    }
}

void testLatency()
{
    check(near(daw::latencyMs(480, 48000.0), 10.0), "480 amostras a 48 kHz = 10 ms");
    check(near(daw::latencyMs(256, 48000.0), 256000.0 / 48000.0), "256 a 48 kHz");
    check(near(daw::latencyMs(441, 44100.0), 10.0), "441 a 44,1 kHz = 10 ms");
    check(near(daw::latencyMs(0, 48000.0), 0.0), "zero amostras");
    check(near(daw::latencyMs(480, 0.0), 0.0), "taxa zero não divide");
    check(near(daw::latencyMs(480, -1.0), 0.0), "taxa negativa não divide");
}

void testSupport()
{
    const std::vector<int> buffers{64, 128, 256, 512};
    check(daw::supportsBuffer(buffers, 256), "256 aceito");
    check(!daw::supportsBuffer(buffers, 300), "300 recusado");
    check(!daw::supportsBuffer({}, 256), "lista vazia recusa");

    const std::vector<double> rates{44100.0, 48000.0, 96000.0};
    check(daw::supportsRate(rates, 48000.0), "48 kHz aceita");
    check(!daw::supportsRate(rates, 22050.0), "22,05 kHz recusada");
    check(!daw::supportsRate(rates, 48000.6), "tolerância de meio hertz");
    check(!daw::supportsRate({}, 48000.0), "lista vazia recusa");
}
}  // namespace

int main()
{
    testDriverNames();
    testLatency();
    testSupport();
    if (failures == 0) {
        std::printf("audio_setup_test: OK\n");
        return 0;
    }
    std::printf("audio_setup_test: %d falha(s)\n", failures);
    return 1;
}
