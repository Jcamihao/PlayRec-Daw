#pragma once

#include "core/Beats.h"
#include "core/Id.h"
#include "core/Note.h"
#include "core/Result.h"
#include "core/Scale.h"
#include "core/Status.h"
#include <cstdint>
#include <functional>
#include <vector>

namespace daw {
class INotes {
public:
    virtual ~INotes() = default;
    virtual Result<Id> add(Id clip, const Note& note) = 0;
    virtual Status update(Id clip, const Note& note) = 0;
    virtual Status remove(Id clip, Id note) = 0;
    virtual Status removeMany(Id clip, const std::vector<Id>& notes) = 0;  // um passo de desfazer
    // Aplica change a todas as notas (mesma quantidade e ordem): um desfazer; falha sem alterar nada.
    using Change = std::function<Result<std::vector<Note>>(std::vector<Note>)>;
    virtual Status transform(Id clip, const Change& change) = 0;
    virtual Result<std::vector<Note>> list(Id clip) const = 0;
    // Ferramentas sobre as notas do clipe: uma operação = um desfazer. Falha sem alterar nada.
    virtual Status quantise(Id clip, Beats grid, double strength) = 0;       // core/MidiTools.h
    virtual Status transpose(Id clip, int semitones) = 0;
    virtual Status humanise(Id clip, Beats timing, int velocity, std::uint64_t seed) = 0;
    virtual Status snapToScale(Id clip, int root, ScaleType type) = 0;  // core/Scale.h (trava de escala)
};
}  // namespace daw
