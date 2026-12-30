#include "core/AmpTone.h"
#include "core/Effect.h"
#include "core/NoiseGate.h"
#include "core/RateBridge.h"

#include <cmath>
#include <iostream>
#include <vector>

namespace {
int failures = 0;

void check(bool condition, const char* what)
{
    if (!condition) {
        std::cerr << "FALHOU: " << what << '\n';
        ++failures;
    }
}

// Seno de 440 Hz passando pela ponte em blocos irregulares: tem de sair como seno, só atrasado.
double worstError(double outer, double inner)
{
    daw::RateBridge bridge;
    bridge.init(outer, inner, 512);
    const double w = 2.0 * 3.14159265358979323846 * 440.0 / outer;
    std::vector<float> all;
    std::vector<float> block;
    const int sizes[] = {1, 512, 7, 128, 480, 3};
    int time = 0;
    for (int k = 0; time < 40000; ++k) {
        const int n = sizes[k % 6];
        block.resize(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            block[static_cast<std::size_t>(i)] = static_cast<float>(std::sin(w * (time + i)));
        }
        bridge.process(block.data(), n, [](float*, int) {});
        all.insert(all.end(), block.begin(), block.end());
        time += n;
    }
    // acha o atraso que melhor casa e mede o pior desvio depois da partida
    double best = 10.0;
    const int limit = static_cast<int>(bridge.latencySeconds() * outer) + 8;
    for (double delay = 0.0; delay <= limit; delay += 0.05) {
        double worst = 0.0;
        for (std::size_t i = 1000; i < all.size() && worst < best; ++i) {
            worst = std::max(worst, std::abs(all[i] - std::sin(w * (static_cast<double>(i) - delay))));
        }
        best = std::min(best, worst);
    }
    return best;
}

}  // namespace

int main()
{
    for (const double outer : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0, 22050.0}) {
        check(worstError(outer, 48000.0) < 0.02, "a ponte de taxa devolve o mesmo sinal");
    }

    daw::NoiseGate gate;
    gate.prepare(48000.0);
    std::vector<float> quiet(48000, 0.001f);  // -60 dB
    gate.process(quiet.data(), 48000, -40.0);
    check(std::abs(quiet.back()) < 1e-5f, "abaixo do limiar o gate fecha");
    std::vector<float> loud(4800, 0.5f);
    gate.process(loud.data(), 4800, -40.0);
    check(loud.back() > 0.49f, "acima do limiar o gate abre");
    std::vector<float> off(100, 0.00001f);
    gate.process(off.data(), 100, -80.0);
    check(off.back() == 0.00001f, "no mínimo o gate fica desligado");

    std::array<daw::Biquad, daw::maxSections> sections{};
    for (const auto& band : daw::ampTone(5.0, 5.0, 5.0)) {
        check(daw::designBand(band, 48000.0, sections) == 0, "em 5 o tom não processa");
    }
    const auto bass = daw::ampTone(10.0, 5.0, 5.0);
    check(daw::responseDb({bass.begin(), bass.end()}, 48000.0, 40.0) > 12.0, "grave em 10 levanta os graves");

    check(daw::parseEffectKind("amp") == daw::EffectKind::amp, "nome amp no console");
    check(daw::effectKindName(daw::EffectKind::amp) == "amp", "nome do efeito amp");

    if (failures == 0) {
        std::cout << "amp_core_test ok\n";
    }
    return failures == 0 ? 0 : 1;
}
