#pragma once

#include <cmath>
#include <string>

// Textos do rodapé (mockup Rodape.dc.html). C++ puro, com teste.
namespace daw::ui::footer {
// Posição "compasso.tempo.semicolcheia" contada de 1; beats a partir do início, em 4/4.
inline std::string positionText(double beats, int beatsPerBar = 4)
{
    const auto sixteenths = static_cast<long long>(std::llround(std::max(0.0, beats) * 4.0));
    const long long bar = sixteenths / (4LL * beatsPerBar);
    const long long rest = sixteenths % (4LL * beatsPerBar);
    return std::to_string(bar + 1) + "." + std::to_string(rest / 4 + 1) + "." + std::to_string(rest % 4 + 1);
}

// Duração "compassos.tempos.semicolcheias" contada de 0.
inline std::string lengthText(double beats, int beatsPerBar = 4)
{
    const auto sixteenths = static_cast<long long>(std::llround(std::max(0.0, beats) * 4.0));
    const long long rest = sixteenths % (4LL * beatsPerBar);
    return std::to_string(sixteenths / (4LL * beatsPerBar)) + "." + std::to_string(rest / 4) + "." + std::to_string(rest % 4);
}

// Duração em minutos e segundos no andamento dado.
inline std::string clockText(double beats, double bpm)
{
    const long long seconds = bpm > 0.0 ? std::llround(beats * 60.0 / bpm) : 0;
    const std::string rest = std::to_string(seconds % 60);
    return std::to_string(seconds / 60) + ":" + (rest.size() < 2 ? "0" + rest : rest);
}
}  // namespace daw::ui::footer
