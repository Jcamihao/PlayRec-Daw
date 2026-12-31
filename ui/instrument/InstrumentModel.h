#pragma once

#include "core/Instrument.h"

#include <algorithm>
#include <cmath>
#include <string>

// Contas puras das telas do Drum rack e do Sampler SFZ (sem JUCE).
namespace daw::ui::instrument {
// "C4" = 60.
inline std::string noteName(int note)
{
    static const char* const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return std::string{names[note % 12]} + std::to_string(note / 12 - 1);
}

// Grade 4x4: o pad 1 (índice 0) fica embaixo, à esquerda. row e column contam de cima e da esquerda.
inline int padAt(int row, int column) { return (3 - row) * 4 + column; }

inline bool isBlackKey(int note)
{
    const int k = note % 12;
    return k == 1 || k == 3 || k == 6 || k == 8 || k == 10;
}

// Teclas brancas de low até antes de note.
inline int whiteKeysBefore(int low, int note)
{
    int count = 0;
    for (int n = low; n < note; ++n) {
        count += isBlackKey(n) ? 0 : 1;
    }
    return count;
}

inline std::string memoryText(std::uint64_t bytes)
{
    const auto mb = (bytes + (1u << 19)) >> 20;
    return std::to_string(std::max<std::uint64_t>(mb, bytes > 0 ? 1 : 0)) + " MB";
}

// "de C#5 a E5": da primeira à última tecla sem amostra; vazio se não falta nenhuma.
inline std::string missingRange(const std::array<KeyZone, 128>& zones)
{
    int first = -1, last = -1;
    for (int n = 0; n < 128; ++n) {
        if (zones[static_cast<std::size_t>(n)] == KeyZone::missingSample) {
            first = first < 0 ? n : first;
            last = n;
        }
    }
    if (first < 0) {
        return {};
    }
    return first == last ? "em " + noteName(first) : "de " + noteName(first) + " a " + noteName(last);
}

inline std::string missingText(int samples)
{
    return samples == 1 ? "Falta 1 amostra" : "Faltam " + std::to_string(samples) + " amostras";
}

// Posições (0 a 1) da curva ADSR desenhada: cada trecho cresce com o log do seu tempo.
struct Envelope {
    double attackEnd, decayEnd, holdEnd, releaseEnd, sustain;
};
inline double logNorm(double value, double low, double high)
{
    return std::clamp(std::log(value / low) / std::log(high / low), 0.0, 1.0);
}
inline Envelope envelope(double attackMs, double decayMs, double sustainPct, double releaseMs)
{
    Envelope e;
    e.attackEnd = 0.02 + 0.16 * logNorm(attackMs, 1.0, 5000.0);
    e.decayEnd = e.attackEnd + 0.06 + 0.18 * logNorm(decayMs, 1.0, 10000.0);
    e.holdEnd = e.decayEnd + 0.20;
    e.releaseEnd = e.holdEnd + 0.04 + 0.24 * logNorm(releaseMs, 1.0, 10000.0);
    e.sustain = std::clamp(sustainPct / 100.0, 0.0, 1.0);
    return e;
}
}  // namespace daw::ui::instrument
