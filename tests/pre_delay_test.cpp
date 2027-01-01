#include "core/PreDelay.h"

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
    daw::PreDelay delay;
    delay.prepare(1000.0, 0.2);  // 1 amostra = 1 ms
    std::vector<float> left(64, 0.0f), right(64, 0.0f);
    float* data[2] = {left.data(), right.data()};

    left[0] = 1.0f;
    right[1] = -1.0f;
    allocations = 0;
    delay.process(data, 2, 64, 20);
    check(allocations == 0, "processar não aloca");
    check(left[20] == 1.0f && right[21] == -1.0f && left[0] == 0.0f && left[19] == 0.0f, "impulso sai 20 ms depois, por canal");

    delay.reset();
    for (int i = 0; i < 64; ++i) {
        left[static_cast<std::size_t>(i)] = static_cast<float>(i);
    }
    delay.process(data, 1, 64, 0);
    bool same = true;
    for (int i = 0; i < 64; ++i) {
        same = same && left[static_cast<std::size_t>(i)] == static_cast<float>(i);
    }
    check(same, "atraso 0 deixa o áudio igual");

    // troca de atraso com sinal constante: a fusão não cria degrau (depois de o anel ter o sinal)
    delay.reset();
    std::vector<float> block(2048, 1.0f);
    float* mono[1] = {block.data()};
    delay.process(mono, 1, 2048, 10);
    std::fill(block.begin(), block.end(), 1.0f);
    delay.process(mono, 1, 2048, 150);
    float worst = 0.0f;
    for (const float v : block) {
        worst = std::max(worst, std::abs(v - 1.0f));
    }
    check(worst < 1e-6f, "trocar o atraso não cria degrau");

    delay.reset();
    std::fill(left.begin(), left.end(), 0.0f);
    left[0] = 1.0f;
    for (int i = 0; i < 4; ++i) {
        delay.process(data, 1, 64, 100000);  // acima do reservado: limita
        if (i == 3) {
            check(left[8] == 1.0f, "atraso limitado ao máximo (200 ms)");
        }
        std::fill(left.begin(), left.end(), 0.0f);
    }

    if (failures == 0) {
        std::cout << "pre_delay_test OK\n";
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
