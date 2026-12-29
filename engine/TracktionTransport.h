#pragma once

#include "core/Id.h"
#include "core/ports/ITransport.h"

#include <optional>
#include <set>

namespace daw {
class EngineContext;

class TracktionTransport : public ITransport {
public:
    explicit TracktionTransport(EngineContext& context) : context_(context) {}

    Status play() override;
    Status stop() override;
    Status record() override;
    Status seek(Seconds position) override;
    Result<Seconds> position() const override;
    Status setTempo(Bpm tempo) override;
    Status setLoop(Beats from, Beats to) override;
    Status setLoopEnabled(bool enabled) override;
    Status setMetronome(bool enabled) override;
    Status setCountIn(CountIn countIn) override;

private:
    EngineContext& context_;
    std::optional<std::set<Id>> clipsBeforeRecording_;  // clipes da timeline antes de gravar
};
}  // namespace daw
