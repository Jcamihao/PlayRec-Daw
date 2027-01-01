// Teste do núcleo de EQ: curva de resposta contra valores analíticos. Rodar com g++ -std=c++20.
#include "core/EqDesign.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include <vector>

// Conta alocações: o processamento na thread de áudio não pode alocar.
namespace {
std::size_t allocations = 0;
}
void* operator new(std::size_t size)
{
    ++allocations;
    if (void* p = std::malloc(size > 0 ? size : 1)) {
        return p;
    }
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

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

    // Processamento no tempo: troca de topologia sem clique e sem resto de NaN.
    {
        daw::BandFilter filter;
        BandSettings s{true, BandType::bell, 1000.0, 12.0, 1.0, 12};
        float phase = 0.0f, last = 0.0f, maxStep = 0.0f;
        std::vector<float> block(64);
        float* data[1] = {block.data()};
        const auto runBlocks = [&](int blocks) {
            for (int b = 0; b < blocks; ++b) {
                for (auto& x : block) {
                    x = 0.2f * std::sin(phase);
                    phase += 0.0131f;  // ~100 Hz
                }
                filter.update(s, fs);
                filter.process(data, 1, static_cast<int>(block.size()));
                for (const float y : block) {
                    maxStep = std::max(maxStep, std::fabs(y - last));
                    last = y;
                }
            }
        };
        runBlocks(100);
        maxStep = 0.0f;
        const BandType types[] = {BandType::lowCut, BandType::bell, BandType::highCut, BandType::notch};
        for (const auto type : types) {
            s.type = type;
            s.slopeDb = 48;
            runBlocks(100);
            s.enabled = false;
            runBlocks(100);
            s.enabled = true;
            runBlocks(100);
        }
        const bool smooth = maxStep < 0.02f;
        std::printf("%s troca de tipo/ligada sem salto: maior passo %.4f\n", smooth ? "ok  " : "FAIL", maxStep);
        failures += smooth ? 0 : 1;

        s = {true, BandType::bell, 1000.0, 6.0, 1.0, 12};
        runBlocks(10);
        block.assign(block.size(), std::numeric_limits<float>::quiet_NaN());
        filter.process(data, 1, static_cast<int>(block.size()));
        runBlocks(10);
        const bool recovered = std::isfinite(last);
        std::printf("%s recupera depois de NaN na entrada\n", recovered ? "ok  " : "FAIL");
        failures += recovered ? 0 : 1;
    }

    {
        daw::OutputGain out;
        std::vector<float> left(256, 0.5f), right(256, 0.5f);
        float* data[2] = {left.data(), right.data()};
        const std::size_t before = allocations;
        out.process(data, 2, 256, 0.0, fs);
        const bool untouched = left[0] == 0.5f && left[255] == 0.5f;
        float previous = 0.5f, maxStep = 0.0f;
        for (int block = 0; block < 200; ++block) {
            left.assign(left.size(), 0.5f);  // mesmo tamanho: não aloca
            right.assign(right.size(), 0.5f);
            for (int done = 0; done < 256; done += 32) {
                float* part[2] = {data[0] + done, data[1] + done};
                out.process(part, 2, 32, 12.0, fs);
            }
            for (const float x : left) {
                maxStep = std::fmax(maxStep, std::fabs(x - previous));
                previous = x;
            }
        }
        const bool noAlloc = allocations == before;
        expectNear("saída +12 dB", 20.0 * std::log10(left[255] / 0.5), 12.0, 0.01);
        expectNear("saída +12 dB no canal direito", 20.0 * std::log10(right[255] / 0.5), 12.0, 0.01);
        const bool ok = untouched && noAlloc && maxStep < 0.01f;
        std::printf("%s saída: 0 dB não toca, sem alocação, rampa sem salto (maior passo %.4f)\n", ok ? "ok  " : "FAIL",
                    maxStep);
        failures += ok ? 0 : 1;
    }

    std::printf("%s (%d falhas)\n", failures == 0 ? "PASSOU" : "FALHOU", failures);
    return failures == 0 ? 0 : 1;
}
