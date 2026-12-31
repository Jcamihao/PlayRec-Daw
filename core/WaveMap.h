#pragma once

#include <algorithm>
#include <cmath>
#include <utility>

// Onde, no arquivo, está o que um trecho do clipe de áudio toca. Tempos em segundos.
namespace daw {
struct ClipSource {
    double length = 0.0;      // duração do clipe na timeline
    double offset = 0.0;      // início dentro da fonte, no tempo da timeline
    double speed = 1.0;       // segundos de arquivo por segundo de timeline
    double loopStart = 0.0;
    double loopLength = 0.0;  // 0 = sem loop
};

// Trecho [from, to] do arquivo tocado entre os instantes t0 e t1 do clipe (t0 <= t1).
// Se o trecho atravessa a volta do loop, devolve o loop inteiro.
inline std::pair<double, double> sourceSpan(const ClipSource& clip, double t0, double t1)
{
    double from = clip.offset + t0;
    double to = clip.offset + t1;
    if (clip.loopLength > 0.0) {
        const double width = to - from;
        from = clip.loopStart + std::fmod(std::max(0.0, from), clip.loopLength);
        to = from + width;
        if (to > clip.loopStart + clip.loopLength) {
            from = clip.loopStart;
            to = clip.loopStart + clip.loopLength;
        }
    }
    return {from * clip.speed, to * clip.speed};
}
}  // namespace daw
