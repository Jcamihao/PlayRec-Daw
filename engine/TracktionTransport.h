#pragma once

#include "core/ports/ITransport.h"

#include <memory>

namespace daw {
class EngineContext;
class RecordingCapture;

class TracktionTransport : public ITransport {
public:
    explicit TracktionTransport(EngineContext& context);
    ~TracktionTransport() override;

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
    std::unique_ptr<RecordingCapture> capture_;  // transforma em takes o que for gravado
};
}  // namespace daw
