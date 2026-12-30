#pragma once

#include "core/MidiTools.h"
#include "core/Pitch.h"
#include "core/Result.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace daw {
enum class ScaleType { major, minor, harmonicMinor, dorian, mixolydian, pentatonicMajor, pentatonicMinor };

// Semitones a partir da tônica que pertencem à escala.
inline std::vector<int> scaleIntervals(ScaleType type)
{
    switch (type) {
    case ScaleType::major: return {0, 2, 4, 5, 7, 9, 11};
    case ScaleType::minor: return {0, 2, 3, 5, 7, 8, 10};
    case ScaleType::harmonicMinor: return {0, 2, 3, 5, 7, 8, 11};
    case ScaleType::dorian: return {0, 2, 3, 5, 7, 9, 10};
    case ScaleType::mixolydian: return {0, 2, 4, 5, 7, 9, 10};
    case ScaleType::pentatonicMajor: return {0, 2, 4, 7, 9};
    case ScaleType::pentatonicMinor: return {0, 3, 5, 7, 10};
    }
    return {};
}

// Nome usado no console. Sem nome conhecido: nullopt.
inline std::optional<ScaleType> scaleFromName(std::string_view name)
{
    if (name == "major") return ScaleType::major;
    if (name == "minor") return ScaleType::minor;
    if (name == "harmonic-minor") return ScaleType::harmonicMinor;
    if (name == "dorian") return ScaleType::dorian;
    if (name == "mixolydian") return ScaleType::mixolydian;
    if (name == "pentatonic") return ScaleType::pentatonicMajor;
    if (name == "minor-pentatonic") return ScaleType::pentatonicMinor;
    return std::nullopt;
}

// root = tônica 0..11 (0 = dó). Vale para qualquer oitava.
inline bool inScale(int pitch, int root, ScaleType type)
{
    const int relative = ((pitch - root) % 12 + 12) % 12;
    const auto intervals = scaleIntervals(type);
    return std::find(intervals.begin(), intervals.end(), relative) != intervals.end();
}

// Altura da escala mais perto de pitch (0..127). Empate: a de baixo, para o resultado ser sempre o mesmo.
inline int snapToScale(int pitch, int root, ScaleType type)
{
    for (int distance = 0; distance <= 127; ++distance) {
        const int below = pitch - distance;
        if (below >= 0 && inScale(below, root, type)) {
            return below;
        }
        const int above = pitch + distance;
        if (distance > 0 && above <= 127 && inScale(above, root, type)) {
            return above;
        }
    }
    return pitch;  // não acontece: toda escala tem pelo menos uma altura em cada oitava
}

// Puxa cada nota para a escala. Não muda início, duração nem velocidade.
inline Result<Notes> snapNotes(Notes notes, int root, ScaleType type)
{
    for (auto& note : notes) {
        note.pitch = *Pitch::from(snapToScale(note.pitch.value(), root, type));
    }
    return notes;
}
}  // namespace daw
