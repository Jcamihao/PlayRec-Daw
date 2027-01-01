#pragma once

#include "core/ports/INotes.h"

namespace daw {
class EngineContext;

class TracktionNotes : public INotes {
public:
    explicit TracktionNotes(EngineContext& context) : context_(context) {}

    Result<Id> add(Id clip, const Note& note) override;
    Status update(Id clip, const Note& note) override;
    Status removeMany(Id clip, const std::vector<Id>& notes) override;
    Status transform(Id clip, const Change& change) override;
    Status remove(Id clip, Id note) override;
    Result<std::vector<Note>> list(Id clip) const override;
    Status quantise(Id clip, Beats grid, double strength) override;
    Status transpose(Id clip, int semitones) override;
    Status humanise(Id clip, Beats timing, int velocity, std::uint64_t seed) override;
    Status snapToScale(Id clip, int root, ScaleType type) override;

private:
    EngineContext& context_;
};
}  // namespace daw
