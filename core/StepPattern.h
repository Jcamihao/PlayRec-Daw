#pragma once

#include "core/Beats.h"

#include <cmath>
#include <vector>

namespace daw {
// Grade de passos (StepClip): cada linha é uma altura e tem uma célula por passo.
constexpr int kMinSteps = 2;
constexpr int kMaxSteps = 64;

struct StepCell {
    bool on = false;
    int velocity = 100;  // 1..127
};

struct StepRow {
    int pitch = 60;  // 0..127
    std::vector<StepCell> cells;
};

inline bool validStepCount(int steps)
{
    return steps >= kMinSteps && steps <= kMaxSteps;
}

// Duração de um passo em batidas: entre 1/64 de batida e 4 batidas (uma semibreve em 4/4).
inline bool validStepLength(Beats length)
{
    return std::isfinite(length.value) && length.value >= 1.0 / 64.0 && length.value <= 4.0;
}

inline bool validVelocity(int velocity)
{
    return velocity >= 1 && velocity <= 127;
}
}  // namespace daw
