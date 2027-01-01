#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <utility>
#include <vector>

// Resposta em frequência por varredura: toca uma senoide que sobe de 20 Hz a 20 kHz e compara a saída com a entrada.
namespace daw {
inline constexpr std::size_t kSweepSamples = 32768;
inline constexpr std::size_t kSweepFft = 65536;  // a sobra em zeros recolhe a cauda

// Varredura logarítmica em 'rate' Hz, a -18 dB, com as pontas suavizadas.
inline std::vector<float> makeSweep(double rate)
{
    constexpr double pi = 3.14159265358979323846;
    const double low = 20.0, high = std::min(20000.0, rate * 0.45);
    const double seconds = static_cast<double>(kSweepSamples) / rate;
    const double k = std::log(high / low);
    std::vector<float> out(kSweepSamples);
    for (std::size_t i = 0; i < kSweepSamples; ++i) {
        const double t = static_cast<double>(i) / rate;
        const double phase = 2.0 * pi * low * seconds / k * (std::exp(t / seconds * k) - 1.0);
        const double fade = std::min({1.0, static_cast<double>(i) / 256.0, static_cast<double>(kSweepSamples - i) / 256.0});
        out[i] = static_cast<float>(0.125 * fade * std::sin(phase));
    }
    return out;
}

// FFT radix-2 no lugar; o tamanho precisa ser potência de 2.
inline void fft(std::vector<std::complex<double>>& a)
{
    constexpr double pi = 3.14159265358979323846;
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(a[i], a[j]);
        }
    }
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const auto step = std::polar(1.0, -2.0 * pi / static_cast<double>(len));
        for (std::size_t i = 0; i < n; i += len) {
            std::complex<double> w{1.0, 0.0};
            for (std::size_t j = 0; j < len / 2; ++j) {
                const auto u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= step;
            }
        }
    }
}

// Potência da resposta (saída sobre entrada) em cada raia, de 0 à metade da taxa; raia k = k * rate / kSweepFft.
// Onde a entrada quase não tem energia (fora da varredura) repete a raia válida mais próxima.
inline std::vector<double> transferPower(const std::vector<float>& in, const std::vector<float>& out)
{
    std::vector<std::complex<double>> x(kSweepFft), y(kSweepFft);
    for (std::size_t i = 0; i < std::min(in.size(), kSweepFft); ++i) {
        x[i] = in[i];
    }
    for (std::size_t i = 0; i < std::min(out.size(), kSweepFft); ++i) {
        y[i] = out[i];
    }
    fft(x);
    fft(y);
    const std::size_t bins = kSweepFft / 2 + 1;
    double peak = 0.0;
    for (std::size_t k = 0; k < bins; ++k) {
        peak = std::max(peak, std::norm(x[k]));
    }
    std::vector<double> power(bins, -1.0);
    std::size_t first = bins, last = 0;
    for (std::size_t k = 0; k < bins; ++k) {
        if (std::norm(x[k]) > peak * 1e-6) {
            power[k] = std::norm(y[k]) / std::norm(x[k]);
            first = std::min(first, k);
            last = k;
        }
    }
    for (std::size_t k = 0; k < bins; ++k) {
        if (power[k] < 0.0) {
            power[k] = first < bins ? power[std::clamp(k, first, last)] : 0.0;
            power[k] = std::max(0.0, power[k]);
        }
    }
    return power;
}
}  // namespace daw
