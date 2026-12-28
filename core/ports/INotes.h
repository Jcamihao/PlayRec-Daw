#pragma once

#include "core/Id.h"
#include "core/Note.h"
#include "core/Result.h"
#include "core/Status.h"
#include <vector>

namespace daw {
class INotes {
public:
    virtual ~INotes() = default;
    virtual Result<Id> add(Id clip, const Note& note) = 0;
    virtual Status update(Id clip, const Note& note) = 0;
    virtual Status remove(Id clip, Id note) = 0;
    virtual Result<std::vector<Note>> list(Id clip) const = 0;
};
}  // namespace daw
