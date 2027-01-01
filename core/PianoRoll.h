#pragma once

#include "core/Note.h"
#include "core/Seek.h"

#include <algorithm>
#include <cmath>
#include <vector>

// Geometria e gestos do piano roll. Puro: a tela só desenha e repassa o ponteiro.
namespace daw::roll {
constexpr double kMinLength = 0.0625;  // 1/64: menor nota que um gesto deixa
constexpr float kEdgePx = 6.0f;        // borda direita que redimensiona

struct View {
    float width = 0.0f;
    float height = 0.0f;
    double scroll = 0.0;    // tempo na borda esquerda
    double visible = 4.0;   // tempos na largura
    std::vector<int> rows;  // alturas de cima para baixo

    float xOf(double beat) const { return visible > 0.0 ? static_cast<float>((beat - scroll) / visible * width) : 0.0f; }
    double beatAt(float x) const { return width > 0.0f ? scroll + static_cast<double>(x) / width * visible : scroll; }
    float rowHeight() const { return rows.empty() ? 0.0f : height / static_cast<float>(rows.size()); }
    int rowAt(float y) const
    {
        const float h = rowHeight();
        return h <= 0.0f ? 0 : std::clamp(static_cast<int>(y / h), 0, static_cast<int>(rows.size()) - 1);
    }
    int pitchAt(float y) const { return rows.empty() ? 60 : rows[static_cast<std::size_t>(rowAt(y))]; }
    int rowOfPitch(int pitch) const
    {
        const auto found = std::find(rows.begin(), rows.end(), pitch);
        return found == rows.end() ? -1 : static_cast<int>(found - rows.begin());
    }
};

// Alturas mostradas: só as que têm nota (fold), ou `count` seguidas a partir de `top`.
inline std::vector<int> rowsFor(const std::vector<Note>& notes, bool fold, int top, int count)
{
    std::vector<int> rows;
    if (fold && !notes.empty()) {
        for (const auto& note : notes) {
            rows.push_back(note.pitch.value());
        }
        std::sort(rows.rbegin(), rows.rend());
        rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
        return rows;
    }
    count = std::clamp(count, 1, 128);
    top = std::clamp(top, count - 1, 127);
    for (int i = 0; i < count; ++i) {
        rows.push_back(top - i);
    }
    return rows;
}

struct Hit {
    int index = -1;  // nota na lista; -1 = vazio
    bool edge = false;
};

// A última nota desenhada fica por cima.
inline Hit hitNote(const View& view, const std::vector<Note>& notes, float x, float y)
{
    if (view.rows.empty()) {
        return {};
    }
    const int pitch = view.pitchAt(y);
    for (int i = static_cast<int>(notes.size()) - 1; i >= 0; --i) {
        const auto& note = notes[static_cast<std::size_t>(i)];
        if (note.pitch.value() != pitch) {
            continue;
        }
        const float left = view.xOf(note.start.value);
        const float right = std::max(left + 3.0f, view.xOf(note.start.value + note.length.value));
        if (x >= left && x <= right) {
            return {i, x >= right - std::min(kEdgePx, (right - left) * 0.5f)};
        }
    }
    return {};
}

// Nota criada no ponto: começa na célula da grade e dura uma célula (cabe no clipe).
inline Note noteAt(double beat, int pitch, double grid, bool free, double clipLength, int velocity = 100)
{
    double start = free || grid <= 0.0 ? beat : std::floor(beat / grid) * grid;
    start = std::clamp(start, 0.0, std::max(0.0, clipLength - kMinLength));
    const double length = std::clamp(grid > 0.0 ? grid : 1.0, kMinLength, std::max(kMinLength, clipLength - start));
    return Note{0, *Pitch::from(std::clamp(pitch, 0, 127)), Beats{start}, Beats{length}, *Velocity::from(velocity)};
}

// Arrasto do corpo: o deslocamento anda pela grade e a altura pelas linhas. Fica dentro do clipe.
inline Note moved(Note note, double deltaBeats, int deltaPitch, double grid, bool free, double clipLength)
{
    const double delta = free || grid <= 0.0 ? deltaBeats : std::round(deltaBeats / grid) * grid;
    note.start = Beats{std::clamp(note.start.value + delta, 0.0, std::max(0.0, clipLength - kMinLength))};
    note.pitch = *Pitch::from(std::clamp(note.pitch.value() + deltaPitch, 0, 127));
    return note;
}

// Arrasto da borda direita: o fim prende à grade.
inline Note resized(Note note, double endBeat, double grid, bool free)
{
    const double end = snapToGrid(endBeat, grid, free);
    const double least = free || grid <= 0.0 ? kMinLength : grid;
    note.length = Beats{std::max(least, end - note.start.value)};
    return note;
}
}  // namespace daw::roll
