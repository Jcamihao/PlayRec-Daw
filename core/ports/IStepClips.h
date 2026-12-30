#pragma once

#include "core/Beats.h"
#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"
#include "core/StepPattern.h"

#include <vector>

namespace daw {
class IStepClips {
public:
    virtual ~IStepClips() = default;
    // Cria clipe de passos na faixa MIDI. Duração = passos x tamanho do passo.
    virtual Result<Id> add(Id track, Beats at, int steps, Beats stepLength) = 0;
    virtual Status setPitch(Id clip, int row, int pitch) = 0;
    virtual Status setStep(Id clip, int row, int step, bool on, int velocity) = 0;
    virtual Result<std::vector<StepRow>> list(Id clip) const = 0;
};
}  // namespace daw
