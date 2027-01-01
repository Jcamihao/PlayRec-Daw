#include "ui/timeline/TimelineShapes.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace daw::ui {
namespace {
// Gerador do design: s = s * 16807 % (2^31 - 1), devolve s / (2^31 - 1).
class Lcg {
public:
    explicit Lcg(std::int64_t seed) : state_{seed} {}
    double next()
    {
        state_ = (state_ * 16807) % 2147483647;
        return static_cast<double>(state_) / 2147483647.0;
    }

private:
    std::int64_t state_;
};

double round1(double value)  // toFixed(1) do design
{
    return std::round(value * 10.0) / 10.0;
}
}  // namespace

ShapePath waveShape(ShapeKind kind, double bars, int seed)
{
    constexpr double kPi = 3.14159265358979323846;
    Lcg rnd{static_cast<std::int64_t>(seed) * 977 + 13};
    // Teto de pontos: um clipe de uma hora teria 140 mil, redesenhados a cada repintura.
    const int n = static_cast<int>(std::lround(std::min(bars, 128.0) * 28));
    std::vector<double> up(static_cast<std::size_t>(n) + 1), down(static_cast<std::size_t>(n) + 1);
    for (int i = 0; i <= n; ++i) {
        const double beat = std::fmod(i / 7.0, 1.0);
        const double bar = i / 28.0;
        const bool odd = (i / 7) % 2 == 1;
        double a = 0.0;
        if (kind == ShapeKind::drum) {
            a = std::exp(-beat * (odd ? 3.0 : 5.0)) * (odd ? 0.95 : 0.75) + 0.05 + rnd.next() * 0.12;
        } else if (kind == ShapeKind::voice) {
            const double s = std::sin(bar * kPi * 1.02);
            a = std::max(0.02, s * s * (0.35 + rnd.next() * 0.6) * (std::fmod(bar, 4.0) > 3.3 ? 0.08 : 1.0));
        } else {
            a = (0.3 + 0.4 * std::exp(-std::fmod(i / 14.0, 1.0) * 1.6)) * (0.65 + rnd.next() * 0.5);
        }
        a = std::min(0.97, a) * 47.0;
        up[static_cast<std::size_t>(i)] = round1(50.0 - a);
        down[static_cast<std::size_t>(i)] = round1(50.0 + a);
    }
    ShapePath shape;
    shape.width = static_cast<float>(n);
    shape.path.startNewSubPath(0.0f, static_cast<float>(up[0]));
    for (int i = 1; i <= n; ++i) {
        shape.path.lineTo(static_cast<float>(i), static_cast<float>(up[static_cast<std::size_t>(i)]));
    }
    for (int i = n; i >= 0; --i) {
        shape.path.lineTo(static_cast<float>(i), static_cast<float>(down[static_cast<std::size_t>(i)]));
    }
    shape.path.closeSubPath();
    return shape;
}

ShapePath midiShape(ShapeKind kind, double bars)
{
    constexpr double roots[] = {70, 52, 34, 60};
    ShapePath shape;
    bars = std::min(bars, 512.0);  // mesmo teto para as notas de desenho
    shape.width = static_cast<float>(bars * 16);
    const auto note = [&shape](double x, double y, double w) {
        shape.path.addRectangle(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), 5.0f);
    };
    const int count = static_cast<int>(std::lround(bars));
    for (int b = 0; b < count; ++b) {
        const double root = roots[b % 4];
        const double x = b * 16.0;
        if (kind == ShapeKind::bass) {
            const double steps[] = {0, 3, 6, 8, 11, 14};
            for (int i = 0; i < 6; ++i) {
                note(x + steps[i], root - (i % 3 == 2 ? 22.0 : 0.0), 1.8);
            }
        } else if (kind == ShapeKind::keys) {
            const double starts[] = {0, 6, 10};
            const double offsets[] = {0, 14, 26};
            for (const double s : starts) {
                for (const double o : offsets) {
                    note(x + s, root + 12 - o, s == 0 ? 5.0 : 3.0);
                }
            }
        } else {
            for (const double o : {0.0, 14.0, 26.0, 40.0}) {
                note(x, root + 18 - o, 15.4);
            }
        }
    }
    return shape;
}
}  // namespace daw::ui
