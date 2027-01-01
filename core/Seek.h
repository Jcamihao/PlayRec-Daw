#pragma once

#include <algorithm>
#include <cmath>
#include <optional>

// Agulha: grade da régua, conversão para segundos e rolagem para seguir o cursor. Puro, com teste.
namespace daw {
// Posição em tempos presa à grade; free (Alt ou Shift) mantém o ponto exato. Nunca antes do início.
inline double snapToGrid(double beats, double grid, bool free)
{
    const double value = free || grid <= 0.0 ? beats : std::round(beats / grid) * grid;
    return std::max(0.0, value);
}

// Grade da régua: um tempo; com o zoom afastado (menos de 8 px por tempo), um compasso de 4/4.
inline double rulerGrid(double pixelsPerBeat) { return pixelsPerBeat < 8.0 ? 4.0 : 1.0; }

inline double secondsAt(double beats, double bpm) { return bpm > 0.0 ? beats * 60.0 / bpm : 0.0; }

// Seguir a agulha por página: quando ela sai da vista (ou passa de 95%), devolve o novo início,
// com a agulha a 5% da borda esquerda. nullopt: não precisa rolar. Vale em qualquer unidade.
inline std::optional<double> followScroll(double cursor, double scroll, double visible)
{
    if (visible <= 0.0 || (cursor >= scroll && cursor <= scroll + visible * 0.95)) {
        return std::nullopt;
    }
    return std::max(0.0, cursor - visible * 0.05);
}
}  // namespace daw
