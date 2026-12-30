#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace daw {
// Ganho em dB de um IR em cada frequência de freqs (Hz), a partir da potência de cada raia da FFT
// (raia k = k * binHz). Cada ponto é a média da potência em 1/6 de oitava, para a curva não virar um pente;
// sem raia na banda, interpola entre as vizinhas. Piso de -100 dB.
inline std::vector<double> irBandDb(const std::vector<double>& power, double binHz, const std::vector<double>& freqs)
{
    std::vector<double> out(freqs.size(), -100.0);
    if (power.size() < 2 || !(binHz > 0.0)) {
        return out;
    }
    const double half = std::pow(2.0, 1.0 / 12.0);
    const auto last = static_cast<double>(power.size() - 1);
    for (std::size_t i = 0; i < freqs.size(); ++i) {
        const double lowBin = std::ceil(freqs[i] / half / binHz);
        const double highBin = std::floor(freqs[i] * half / binHz);
        double value = 0.0;
        if (highBin >= lowBin && lowBin <= last) {
            const auto from = static_cast<std::size_t>(std::max(0.0, lowBin));
            const auto to = static_cast<std::size_t>(std::min(last, highBin));
            for (std::size_t k = from; k <= to; ++k) {
                value += power[k];
            }
            value /= static_cast<double>(to - from + 1);
        } else {
            const double at = std::clamp(freqs[i] / binHz, 0.0, last);
            const auto k = static_cast<std::size_t>(std::min(at, last - 1.0));
            const double t = at - static_cast<double>(k);
            value = power[k] * (1.0 - t) + power[k + 1] * t;
        }
        out[i] = std::max(-100.0, 10.0 * std::log10(std::max(value, 1e-10)));
    }
    return out;
}
}  // namespace daw
