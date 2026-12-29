#pragma once

#include "core/Beats.h"
#include "core/Bpm.h"
#include "core/CountIn.h"
#include "core/Result.h"
#include "core/Seconds.h"
#include "core/Status.h"

namespace daw {
class ITransport {
public:
    virtual ~ITransport() = default;
    virtual Status play() = 0;
    virtual Status stop() = 0;
    virtual Status record() = 0;
    virtual Status seek(Seconds position) = 0;
    virtual Result<Seconds> position() const = 0;
    virtual Status setTempo(Bpm tempo) = 0;
    virtual Status setLoop(Beats from, Beats to) = 0;
    virtual Status setLoopEnabled(bool enabled) = 0;
    virtual Status setMetronome(bool enabled) = 0;
    virtual Status setCountIn(CountIn countIn) = 0;
};
}  // namespace daw
