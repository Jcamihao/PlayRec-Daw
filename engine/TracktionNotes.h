#pragma once

#include "core/ports/INotes.h"

namespace daw {
class EngineContext;

class TracktionNotes : public INotes {
public:
    explicit TracktionNotes(EngineContext& context) : context_(context) {}

    Result<Id> add(Id clip, const Note& note) override;
    Status update(Id clip, const Note& note) override;
    Status remove(Id clip, Id note) override;
    Result<std::vector<Note>> list(Id clip) const override;

private:
    EngineContext& context_;
};
}  // namespace daw
