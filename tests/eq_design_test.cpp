// Teste do núcleo de EQ: curva de resposta contra valores analíticos. Rodar com g++ -std=c++20.
#include "core/EqDesign.h"

#include <cmath>
#include <cstdio>
#include <vector>

using daw::BandSettings;
using daw::BandType;

namespace {
int failures = 0;
const double fs = 48000.0;

void expectNear(const char* what, double got, double want, double tol)
{
    const bool ok = std::fabs(got - want) <= tol;
    std::printf("%s %s: %.2f dB (esperado %.2f +- %.2f)\n", ok ? "ok  " : "FAIL", what, got, want, tol);
    if (!ok) {
        ++failures;
    }
}

double at(const BandSettings& band, double f)
{
    return daw::responseDb({band}, fs, f);
}
}  // namespace

int main()
{
    BandSettings bell{true, BandType::bell, 1000.0, 6.0, 1.0, 12};
    expectNear("sino +6 dB no centro", at(bell, 1000.0), 6.0, 0.05);
    BandSettings narrow = bell;
    narrow.q = 8.0;
    BandSettings wide = bell;
    wide.q = 0.5;
    expectNear("sino Q 8 a uma oitava do centro (estreito)", at(narrow, 2000.0), 0.0, 0.6);
    expectNear("sino Q 0,5 a uma oitava do centro (largo)", at(wide, 2000.0), 3.8, 0.3);
    expectNear("sino fora do alcance: 0 dB longe", at(bell, 15000.0), 0.0, 0.3);

    BandSettings ls{true, BandType::lowShelf, 200.0, 6.0, 0.707, 12};
    expectNear("shelf grave +6 em 20 Hz", at(ls, 20.0), 6.0, 0.3);
    expectNear("shelf grave 0 dB em 15 kHz", at(ls, 15000.0), 0.0, 0.2);
    BandSettings hs{true, BandType::highShelf, 4000.0, -6.0, 0.707, 12};
    expectNear("shelf agudo -6 em 20 kHz", at(hs, 20000.0), -6.0, 0.6);
    expectNear("shelf agudo 0 dB em 100 Hz", at(hs, 100.0), 0.0, 0.2);

    for (int slope : {12, 24, 48}) {
        BandSettings lc{true, BandType::lowCut, 1000.0, 0.0, 0.707, slope};
        const double below = at(lc, 500.0);  // meia oitava abaixo: efeito já forte
        const double atCut = at(lc, 1000.0);
        const double pass = at(lc, 8000.0);
        std::printf("corta-graves %d dB/oct: 1 kHz %.2f, 500 Hz %.2f, 8 kHz %.2f\n", slope, atCut, below, pass);
        expectNear("corta-graves: -3 dB na frequência de corte", atCut, -3.0, 0.3);
        expectNear("corta-graves: passa agudos (8 kHz)", pass, 0.0, 0.1);
        expectNear("corta-graves: 1 oitava abaixo ~ slope", at(lc, 500.0), -slope, slope * 0.35 + 1.0);
    }
    for (int slope : {12, 24, 48}) {
        BandSettings hc{true, BandType::highCut, 1000.0, 0.0, 0.707, slope};
        expectNear("corta-agudos: -3 dB no corte", at(hc, 1000.0), -3.0, 0.3);
        expectNear("corta-agudos: 1 oitava acima ~ slope", at(hc, 2000.0), -slope, slope * 0.35 + 1.0);
        expectNear("corta-agudos: passa graves (100 Hz)", at(hc, 100.0), 0.0, 0.1);
    }

    BandSettings notch{true, BandType::notch, 1000.0, 0.0, 4.0, 12};
    const double notchDepth = at(notch, 1000.0);
    if (notchDepth > -30.0) {
        std::printf("FAIL notch pouco profundo: %.2f\n", notchDepth);
        ++failures;
    }

    BandSettings off = bell;
    off.enabled = false;
    expectNear("banda desligada: 0 dB", at(off, 1000.0), 0.0, 0.0);
    BandSettings zero = bell;
    zero.gainDb = 0.0;
    expectNear("sino 0 dB: 0 dB", at(zero, 1000.0), 0.0, 0.0);

    std::printf("%s (%d falhas)\n", failures == 0 ? "PASSOU" : "FALHOU", failures);
    return failures == 0 ? 0 : 1;
}
