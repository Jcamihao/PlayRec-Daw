#pragma once

#include "core/Beats.h"
#include "core/Note.h"
#include "core/Pitch.h"
#include "core/Result.h"
#include "core/Velocity.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace daw {
// Ferramentas MIDI sobre a lista de notas de um clipe. Puro: sem motor.
// Mantêm a ordem e o id de cada nota; quem aplica devolve o resultado ao motor.
using Notes = std::vector<Note>;

// Puxa o início de cada nota para a grade. grid em batidas (1 = semínima, 0.25 = semicolcheia).
// strength 0..1: 1 cola na grade, 0.5 anda até a metade, 0 não mexe.
inline Result<Notes> quantise(Notes notes, Beats grid, double strength)
{
    if (!std::isfinite(grid.value) || grid.value <= 0.0) {
        return Error{"grade inválida"};
    }
    if (!std::isfinite(strength) || strength < 0.0 || strength > 1.0) {
        return Error{"força deve estar entre 0 e 1"};
    }
    for (auto& note : notes) {
        const double target = std::round(note.start.value / grid.value) * grid.value;
        note.start = Beats{note.start.value + (target - note.start.value) * strength};
    }
    return notes;
}

// Soma semitons a cada nota. Recusa tudo se alguma nota sairia de 0..127 (nada muda pela metade).
inline Result<Notes> transpose(Notes notes, int semitones)
{
    for (auto& note : notes) {
        const auto pitch = Pitch::from(note.pitch.value() + semitones);
        if (!pitch) {
            return Error{"transposição tira nota da faixa 0..127"};
        }
        note.pitch = *pitch;
    }
    return notes;
}

// Liga as notas: cada uma dura até o próximo início; as do último início vão até end.
inline Result<Notes> legato(Notes notes, Beats end)
{
    const Notes before = notes;
    for (auto& note : notes) {
        double next = end.value;
        for (const auto& other : before) {
            if (other.start.value > note.start.value + 1e-9) {
                next = std::min(next, other.start.value);
            }
        }
        if (next > note.start.value) {
            note.length = Beats{next - note.start.value};
        }
    }
    return notes;
}

// Toca ao contrário dentro do trecho ocupado pelas notas.
inline Result<Notes> reverse(Notes notes)
{
    if (notes.empty()) {
        return notes;
    }
    double first = notes.front().start.value;
    double last = first;
    for (const auto& note : notes) {
        first = std::min(first, note.start.value);
        last = std::max(last, note.start.value + note.length.value);
    }
    for (auto& note : notes) {
        note.start = Beats{first + last - (note.start.value + note.length.value)};
    }
    return notes;
}

// Metade (0,5) ou dobro (2): início e duração contados do começo do clipe.
inline Result<Notes> stretch(Notes notes, double factor)
{
    if (!std::isfinite(factor) || factor <= 0.0) {
        return Error{"fator inválido"};
    }
    for (auto& note : notes) {
        note.start = Beats{note.start.value * factor};
        note.length = Beats{note.length.value * factor};
    }
    return notes;
}

// Reescala as velocidades para o intervalo [low, high] (todas iguais: viram low).
inline Result<Notes> velocityRange(Notes notes, int low, int high)
{
    if (low < 1 || high > 127 || low > high) {
        return Error{"velocidade deve estar entre 1 e 127"};
    }
    int min = 127;
    int max = 1;
    for (const auto& note : notes) {
        min = std::min(min, note.velocity.value());
        max = std::max(max, note.velocity.value());
    }
    for (auto& note : notes) {
        const double unit = max > min ? static_cast<double>(note.velocity.value() - min) / (max - min) : 0.0;
        note.velocity = *Velocity::from(low + static_cast<int>(std::lround(unit * (high - low))));
    }
    return notes;
}

// Subida (ou descida) de velocidade pelo tempo: from no primeiro início, to no último.
inline Result<Notes> velocityRamp(Notes notes, int from, int to)
{
    if (from < 1 || from > 127 || to < 1 || to > 127) {
        return Error{"velocidade deve estar entre 1 e 127"};
    }
    if (notes.empty()) {
        return notes;
    }
    double first = notes.front().start.value;
    double last = first;
    for (const auto& note : notes) {
        first = std::min(first, note.start.value);
        last = std::max(last, note.start.value);
    }
    for (auto& note : notes) {
        const double unit = last > first ? (note.start.value - first) / (last - first) : 0.0;
        note.velocity = *Velocity::from(from + static_cast<int>(std::lround(unit * (to - from))));
    }
    return notes;
}

// Gerador determinístico (splitmix64): mesma semente, mesmo resultado. Serve para testar.
class HumaniseRandom {
public:
    explicit HumaniseRandom(std::uint64_t seed) : state_(seed) {}

    // Número em [-1, 1].
    double next()
    {
        state_ += 0x9E3779B97F4A7C15ULL;
        std::uint64_t z = state_;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        z ^= z >> 31;
        const double unit = static_cast<double>(z >> 11) / 9007199254740992.0;  // [0, 1)
        return unit * 2.0 - 1.0;
    }

private:
    std::uint64_t state_;
};

// Sorteia um desvio de início em [-timing, +timing] batidas e de velocidade em [-velocity, +velocity].
// Início nunca fica negativo; velocidade fica em 1..127.
inline Result<Notes> humanise(Notes notes, Beats timing, int velocity, std::uint64_t seed)
{
    if (!std::isfinite(timing.value) || timing.value < 0.0) {
        return Error{"variação de tempo inválida"};
    }
    if (velocity < 0 || velocity > 127) {
        return Error{"variação de velocidade deve estar entre 0 e 127"};
    }
    HumaniseRandom random{seed};
    for (auto& note : notes) {
        const double shifted = note.start.value + random.next() * timing.value;
        note.start = Beats{shifted < 0.0 ? 0.0 : shifted};
        const int changed = note.velocity.value() + static_cast<int>(std::lround(random.next() * velocity));
        const int clamped = changed < 1 ? 1 : (changed > 127 ? 127 : changed);
        note.velocity = *Velocity::from(clamped);
    }
    return notes;
}
}  // namespace daw
