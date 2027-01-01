#include "core/FeedbackDelay.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <new>
#include <vector>

namespace {
int failures = 0;
int allocations = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        ++failures;
        std::cerr << "FALHOU: " << what << '\n';
    }
}

bool near(double a, double b, double tolerance = 1e-6) { return std::abs(a - b) < tolerance; }

// Soma dos módulos do segundo eco (amostras 200 a 299) de um impulso, e o seu pico.
void secondEcho(double cutoff, double& sum, double& peak)
{
    daw::FeedbackDelay delay;
    delay.prepare(48000.0, 1.0);
    std::vector<float> data(300, 0.0f);
    data[0] = 1.0f;
    float* mono[1] = {data.data()};
    delay.process(mono, 1, 300, 100, 0.5f, 0.0f, 1.0f, cutoff);
    sum = peak = 0.0;
    for (int i = 200; i < 300; ++i) {
        sum += data[static_cast<std::size_t>(i)];
        peak = std::max(peak, static_cast<double>(std::abs(data[static_cast<std::size_t>(i)])));
    }
}
}  // namespace

void* operator new(std::size_t size)
{
    ++allocations;
    if (void* p = std::malloc(size)) {
        return p;
    }
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

int main()
{
    daw::FeedbackDelay delay;
    delay.prepare(1000.0, 2.0);  // 1 amostra = 1 ms
    std::vector<float> left(64, 0.0f), right(64, 0.0f);
    float* data[2] = {left.data(), right.data()};
    left[0] = 1.0f;
    right[2] = 1.0f;
    allocations = 0;
    delay.process(data, 2, 64, 10, 0.5f, 0.8f, 0.6f, 20000.0);
    delay.process(data, 2, 64, 10, 0.5f, 0.8f, 0.6f, 200.0);
    check(allocations == 0, "processar não aloca, com e sem filtro");

    delay.reset();
    std::fill(left.begin(), left.end(), 0.0f);
    std::fill(right.begin(), right.end(), 0.0f);
    left[0] = 1.0f;
    right[2] = 1.0f;
    delay.process(data, 2, 64, 10, 0.5f, 0.8f, 0.6f, 20000.0);
    check(near(left[0], 0.8) && near(left[10], 0.6) && near(left[20], 0.3) && near(left[30], 0.15) && near(right[12], 0.6) &&
              left[12] == 0.0f,
          "sem filtro: seco, ecos caindo pela realimentação, canais separados");

    double openSum = 0.0, openPeak = 0.0, darkSum = 0.0, darkPeak = 0.0;
    secondEcho(20000.0, openSum, openPeak);
    secondEcho(1000.0, darkSum, darkPeak);
    check(near(openPeak, 0.5) && darkPeak < 0.1, "filtro tira o agudo da repetição");
    check(near(darkSum, openSum, 0.01), "filtro não mexe no grave (ganho 1 em 0 Hz)");

    delay.reset();
    std::fill(left.begin(), left.end(), 0.0f);
    left[0] = std::nanf("");
    delay.process(data, 1, 64, 10, 0.5f, 1.0f, 1.0f, 1000.0);
    check(std::isfinite(left[0]) && std::isfinite(left[10]) && std::isfinite(left[63]), "NaN na entrada não fica preso");

    if (failures == 0) {
        std::cout << "feedback_delay_test OK\n";
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
