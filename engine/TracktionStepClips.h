#pragma once

#include "core/ports/IStepClips.h"

namespace daw {
class EngineContext;

class TracktionStepClips : public IStepClips {
public:
    explicit TracktionStepClips(EngineContext& context) : context_(context) {}

    Result<Id> add(Id track, Beats at, int steps, Beats stepLength) override;
    Status setPitch(Id clip, int row, int pitch) override;
    Status setStep(Id clip, int row, int step, bool on, int velocity) override;
    Result<std::vector<StepRow>> list(Id clip) const override;

private:
    EngineContext& context_;
};
}  // namespace daw
