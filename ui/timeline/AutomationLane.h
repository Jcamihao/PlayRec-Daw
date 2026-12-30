#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

// Contas da linha de automação (design Faixas / FolhaFaixa). Sem JUCE: testável em tests/automation_lane_test.cpp.
namespace daw::ui::lane {
struct Pixel {
    double x = 0.0;
    double y = 0.0;
};

// Arraste e criação encaixam em 1/4 de compasso (um tempo), sem passar dos pontos vizinhos.
inline double snapBeats(double beats, double previous = 0.0, double next = std::numeric_limits<double>::max())
{
    return std::max(previous, std::min(next, std::max(0.0, std::round(beats))));
}

// Margem da linha dentro da faixa: menor nas faixas baixas.
inline float pad(float height)
{
    return height < 56.0f ? 5.0f : 9.0f;
}

// Valor de 0 a 1 (0 embaixo) para uma posição y numa faixa que começa em top.
inline double valueAt(double y, double top, double height)
{
    const double margin = pad(static_cast<float>(height));
    const double span = std::max(1.0, height - 2.0 * margin);
    return std::clamp(1.0 - (y - top - margin) / span, 0.0, 1.0);
}

// Posição do fader de volume (0 a 1) usada pelo motor: exp((dB - 6) / 20).
inline double volumePosition(double db)
{
    return db <= -100.0 ? 0.0 : std::clamp(std::exp((db - 6.0) / 20.0), 0.0, 1.0);
}

inline double volumeDb(double position)
{
    return position <= 0.0 ? -100.0 : std::max(-100.0, 20.0 * std::log(position) + 6.0);
}

// Distância de um ponto à linha desenhada (para o clique só valer em cima dela).
inline double distanceToLine(const std::vector<Pixel>& line, Pixel at)
{
    double best = std::numeric_limits<double>::max();
    for (std::size_t i = 1; i < line.size(); ++i) {
        const Pixel a = line[i - 1];
        const Pixel b = line[i];
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double length = dx * dx + dy * dy;
        const double t = length > 0.0 ? std::clamp(((at.x - a.x) * dx + (at.y - a.y) * dy) / length, 0.0, 1.0) : 0.0;
        best = std::min(best, std::hypot(at.x - a.x - t * dx, at.y - a.y - t * dy));
    }
    return best;
}
}  // namespace daw::ui::lane
